#include <scheduler/task_scheduler.hpp>
 
#include <userver/clients/http/component.hpp>
#include <userver/clients/http/component_core.hpp>
#include <userver/clients/http/middlewares/pipeline_component.hpp>
#include <userver/clients/dns/component.hpp>
#include <userver/components/component_context.hpp>
#include <userver/components/minimal_server_component_list.hpp>
#include <userver/server/handlers/http_handler_json_base.hpp>
#include <userver/utils/daemon_run.hpp>
 
#include <nlohmann/json.hpp>
 
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
 
namespace NBackend {
 
using njson = nlohmann::json;
 
struct Coordinates {
    double Lat;
    double Lon;
};
 
struct WeatherInfo {
    double Temperature;
    double WindSpeed;
    std::string Condition;
};
 
struct Place {
    std::string Name;
    std::string Category;
    std::string Address;
    double Lat;
    double Lon;
    double Distance;
};
 
Coordinates GetLocation(userver::clients::http::Client& http) {
    auto response = http.CreateRequest()
        .get("http://ip-api.com/json/")
        .timeout(std::chrono::seconds{5})
        .retry(2)
        .perform();
 
    auto j = njson::parse(response->body());
    return {j["lat"].get<double>(), j["lon"].get<double>()};
}
 
WeatherInfo GetWeather(userver::clients::http::Client& http,
                       const Coordinates& coords) {
    std::string url = "https://api.open-meteo.com/v1/forecast"
                      "?latitude=" + std::to_string(coords.Lat) +
                      "&longitude=" + std::to_string(coords.Lon) +
                      "&current_weather=true";
 
    auto response = http.CreateRequest()
        .get(url)
        .timeout(std::chrono::seconds{5})
        .retry(2)
        .perform();
 
    auto j = njson::parse(response->body());
    auto cw = j["current_weather"];
 
    int code = cw["weathercode"].get<int>();
    std::string condition = "clear";
    if (code >= 61 && code <= 67) condition = "rain";
    else if (code >= 71 && code <= 77) condition = "snow";
    else if (code >= 80 && code <= 82) condition = "rain";
    else if (code >= 95) condition = "thunderstorm";
    else if (code >= 51 && code <= 57) condition = "drizzle";
    else if (code >= 1 && code <= 3) condition = "cloudy";
    else if (code >= 45 && code <= 48) condition = "fog";
 
    return {
        cw["temperature"].get<double>(),
        cw["windspeed"].get<double>(),
        condition
    };
}
 
std::vector<Place> SearchPlaces(userver::clients::http::Client& http,
                                const Coordinates& coords) {
    std::string query = "[out:json][timeout:10];"
        "("
        "node[\"tourism\"~\"museum|gallery\"](around:3000,"
            + std::to_string(coords.Lat) + "," + std::to_string(coords.Lon) + ");"
        "node[\"amenity\"~\"restaurant|cafe|cinema|theatre\"](around:3000,"
            + std::to_string(coords.Lat) + "," + std::to_string(coords.Lon) + ");"
        "node[\"shop\"~\"mall\"](around:3000,"
            + std::to_string(coords.Lat) + "," + std::to_string(coords.Lon) + ");"
        ");"
        "out body 20;";
 
    auto response = http.CreateRequest()
        .post("https://overpass-api.de/api/interpreter")
        .data("data=" + query)
        .timeout(std::chrono::seconds{10})
        .retry(2)
        .perform();
 
    auto j = njson::parse(response->body());
    std::vector<Place> places;
 
    if (j.contains("elements")) {
        for (auto& el : j["elements"]) {
            if (!el.contains("tags") || !el["tags"].contains("name")) continue;
            Place p;
            p.Name = el["tags"]["name"].get<std::string>();
            p.Category = el["tags"].value("amenity",
                         el["tags"].value("tourism",
                         el["tags"].value("shop", "")));
            p.Address = el["tags"].value("addr:street", "") + " " +
                        el["tags"].value("addr:housenumber", "");
            p.Lat = el["lat"].get<double>();
            p.Lon = el["lon"].get<double>();
            p.Distance = 0;
            places.push_back(std::move(p));
        }
    }
 
    return places;
}
 
std::vector<Place> FilterByWeather(const WeatherInfo& weather,
                                   std::vector<Place> places) {
    bool badWeather = (weather.Condition == "rain" ||
                       weather.Condition == "thunderstorm" ||
                       weather.Condition == "snow" ||
                       weather.Condition == "drizzle" ||
                       weather.WindSpeed > 10.0 ||
                       weather.Temperature < -15.0);
 
    if (!badWeather) return places;
 
    std::vector<Place> filtered;
    for (auto& p : places) {
        bool outdoor = (p.Category == "park" ||
                        p.Category == "garden" ||
                        p.Category == "beach");
        if (!outdoor) {
            filtered.push_back(std::move(p));
        }
    }
    return filtered;
}
 
std::vector<Place> ComputeDistances(const Coordinates& origin,
                                    std::vector<Place> places) {
    for (auto& p : places) {
        double dLat = (p.Lat - origin.Lat) * 111320.0;
        double dLon = (p.Lon - origin.Lon) * 111320.0 * 0.6;
        p.Distance = std::sqrt(dLat * dLat + dLon * dLon);
    }
 
    std::sort(places.begin(), places.end(),
        [](const Place& a, const Place& b) { return a.Distance < b.Distance; });
 
    if (places.size() > 10) places.resize(10);
    return places;
}
 
class RecommendHandler final
    : public userver::server::handlers::HttpHandlerJsonBase {
public:
    static constexpr std::string_view kName = "handler-recommend";
 
    RecommendHandler(const userver::components::ComponentConfig& config,
                     const userver::components::ComponentContext& context)
        : HttpHandlerJsonBase(config, context)
        , HttpClient_(
              context.FindComponent<userver::components::HttpClient>()
                  .GetHttpClient())
    {}
 
    userver::formats::json::Value HandleRequestJsonThrow(
        const userver::server::http::HttpRequest&,
        const userver::formats::json::Value&,
        userver::server::request::RequestContext&) const override
    {
        NScheduler::TTaskScheduler scheduler;
 
        auto locationTask = scheduler.Add(
            [this] { return GetLocation(HttpClient_); });
 
        auto coordsRef1 = locationTask.GetFutureResult<const Coordinates&>();
        auto coordsRef2 = locationTask.GetFutureResult<const Coordinates&>();
        auto coordsRef3 = locationTask.GetFutureResult<const Coordinates&>();
 
        auto weatherTask = scheduler.Add(
            [this](const Coordinates& c) {
                return GetWeather(HttpClient_, c);
            },
            coordsRef1);
 
        auto placesTask = scheduler.Add(
            [this](const Coordinates& c) {
                return SearchPlaces(HttpClient_, c);
            },
            coordsRef2);
 
        auto filterTask = scheduler.Add(
            FilterByWeather,
            weatherTask.GetFutureResult<const WeatherInfo&>(),
            placesTask.GetFutureResult<std::vector<Place>>());
 
        auto distTask = scheduler.Add(
            [](const Coordinates& origin, std::vector<Place> places) {
                return ComputeDistances(origin, std::move(places));
            },
            coordsRef3,
            filterTask.GetFutureResult<std::vector<Place>>());
 
        scheduler.ExecuteAll();
 
        auto weather = weatherTask.GetResultSync<const WeatherInfo&>();
        auto places = distTask.GetResultSync<std::vector<Place>>();
        auto coords = locationTask.GetResultSync<const Coordinates&>();
 
        userver::formats::json::ValueBuilder response;
        response["location"]["lat"] = coords.Lat;
        response["location"]["lon"] = coords.Lon;
        response["weather"]["temperature"] = weather.Temperature;
        response["weather"]["wind_speed"] = weather.WindSpeed;
        response["weather"]["condition"] = weather.Condition;
 
        userver::formats::json::ValueBuilder placesJson(
            userver::formats::json::Type::kArray);
        for (auto& p : places) {
            userver::formats::json::ValueBuilder pj;
            pj["name"] = p.Name;
            pj["category"] = p.Category;
            pj["address"] = p.Address;
            pj["distance_m"] = static_cast<int>(p.Distance);
            placesJson.PushBack(std::move(pj));
        }
        response["places"] = std::move(placesJson);
 
        return response.ExtractValue();
    }
 
private:
    userver::clients::http::Client& HttpClient_;
};
 
}  // namespace NBackend
 
int main(int argc, char* argv[]) {
    auto component_list =
        userver::components::MinimalServerComponentList()
            .Append<userver::clients::http::MiddlewarePipelineComponent>()
            .Append<userver::components::HttpClientCore>()
            .Append<userver::components::HttpClient>()
            .Append<userver::clients::dns::Component>()
            .Append<NBackend::RecommendHandler>();
 
    return userver::utils::DaemonMain(argc, argv, component_list);
}