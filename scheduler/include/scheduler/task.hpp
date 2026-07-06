#pragma once
 
#include <scheduler/future.hpp>
#include <scheduler/traits.hpp>
 
#include <atomic>
#include <condition_variable>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <vector>
 
namespace NScheduler {
 
class TTask;
class TTaskScheduler;
 
class ITaskNode {
public:
    virtual ~ITaskNode() = default;
    virtual void Execute() = 0;
    virtual void* RawResult() = 0;
 
    bool IsReady() const { return Ready_.load(std::memory_order_acquire); }
 
    bool ResultWasMoved() const { return ResultMoved_; }
 
    void MarkResultMoved() {
        if (ResultMoved_) {
            throw std::runtime_error("result already moved");
        }
        ResultMoved_ = true;
    }
 
    void AddDependency(std::shared_ptr<ITaskNode> dep) {
        Dependencies_.push_back(std::move(dep));
    }
 
    const std::vector<std::shared_ptr<ITaskNode>>& Dependencies() const {
        return Dependencies_;
    }
 
    void EnsureExecuted() {
        if (IsReady()) return;
        for (auto& dep : Dependencies_) {
            dep->EnsureExecuted();
        }
        Execute();
    }
 
    void WaitUntilReady() {
        std::unique_lock lock(Mutex_);
        ReadyCv_.wait(lock, [this] { return Ready_.load(std::memory_order_relaxed); });
    }
 
    void RethrowIfFailed() {
        if (Exception_) {
            std::rethrow_exception(Exception_);
        }
    }
 
protected:
    void MarkReady() {
        {
            std::lock_guard lock(Mutex_);
            Ready_.store(true, std::memory_order_release);
        }
        ReadyCv_.notify_all();
    }
 
    void StoreException(std::exception_ptr ex) {
        Exception_ = std::move(ex);
        MarkReady();
    }
 
    std::vector<std::shared_ptr<ITaskNode>>& MutableDependencies() {
        return Dependencies_;
    }
 
private:
    std::atomic<bool> Ready_{false};
    std::mutex Mutex_;
    std::condition_variable ReadyCv_;
    bool ResultMoved_{false};
    std::vector<std::shared_ptr<ITaskNode>> Dependencies_;
    std::exception_ptr Exception_;
};
 
namespace NDetail {
 
template <typename T>
struct TArgResolver {
    using StoredType = std::decay_t<T>;
 
    static StoredType Store(T&& val) {
        return std::forward<T>(val);
    }
 
    static T Resolve(StoredType& stored) {
        return std::forward<T>(stored);
    }
 
    static void ExtractDep(StoredType&, std::vector<std::shared_ptr<ITaskNode>>&) {}
};
 
template <typename T>
struct TArgResolver<TFuture<T>> {
    using StoredType = TFuture<T>;
 
    static StoredType Store(TFuture<T> f) {
        return f;
    }
 
    static T Resolve(StoredType& stored) {
        return stored.Get();
    }
 
    static void ExtractDep(StoredType& f, std::vector<std::shared_ptr<ITaskNode>>& deps) {
        deps.push_back(f.GetNode());
    }
};
 
template <typename T>
struct TArgResolver<TFuture<const T&>> {
    using StoredType = TFuture<const T&>;
 
    static StoredType Store(TFuture<const T&> f) {
        return f;
    }
 
    static const T& Resolve(StoredType& stored) {
        return stored.Get();
    }
 
    static void ExtractDep(StoredType& f, std::vector<std::shared_ptr<ITaskNode>>& deps) {
        deps.push_back(f.GetNode());
    }
};
 
template <typename T>
struct TFunctionTraits;
 
template <typename R, typename C, typename Arg>
struct TFunctionTraits<R(C::*)(Arg)> {
    using ArgType = Arg;
};
 
template <typename R, typename C, typename Arg>
struct TFunctionTraits<R(C::*)(Arg) const> {
    using ArgType = Arg;
};
 
template <typename R, typename C, typename Arg>
struct TFunctionTraits<R(C::*)(Arg) &> {
    using ArgType = Arg;
};
 
template <typename R, typename C, typename Arg>
struct TFunctionTraits<R(C::*)(Arg) const &> {
    using ArgType = Arg;
};
 
template <typename R, typename Arg>
struct TFunctionTraits<R(*)(Arg)> {
    using ArgType = Arg;
};
 
template <typename R, typename Arg>
struct TFunctionTraits<R(&)(Arg)> {
    using ArgType = Arg;
};
 
template <typename F>
using FirstArgType = typename TFunctionTraits<decltype(&F::operator())>::ArgType;
 
}  // namespace NDetail
 
template <typename F, typename... Args>
class TTaskNodeImpl : public ITaskNode {
    using StoredArgs = std::tuple<
        typename NDetail::TArgResolver<std::decay_t<Args>>::StoredType...>;
 
    using ResultType = std::invoke_result_t<
        std::decay_t<F>,
        decltype(NDetail::TArgResolver<std::decay_t<Args>>::Resolve(
            std::declval<typename NDetail::TArgResolver<std::decay_t<Args>>::StoredType&>()))...>;
 
public:
    template <typename Fn, typename... As>
    explicit TTaskNodeImpl(Fn&& func, As&&... args)
        : Func_(std::forward<Fn>(func))
        , Args_(NDetail::TArgResolver<std::decay_t<As>>::Store(std::forward<As>(args))...)
    {
        ExtractDeps(TIndexSequenceFor<Args...>{});
    }
 
    void Execute() override {
        if (IsReady()) return;
        try {
            Result_.reset(new ResultType(Invoke(TIndexSequenceFor<Args...>{})));
            MarkReady();
        } catch (...) {
            StoreException(std::current_exception());
        }
    }
 
    void* RawResult() override {
        RethrowIfFailed();
        if (!IsReady()) {
            throw std::runtime_error("task not executed yet");
        }
        return Result_.get();
    }
 
private:
    template <size_t... Is>
    ResultType Invoke(TIndexSequence<Is...>) {
        return std::invoke(
            Func_,
            NDetail::TArgResolver<std::decay_t<Args>>::Resolve(std::get<Is>(Args_))...);
    }
 
    template <size_t... Is>
    void ExtractDeps(TIndexSequence<Is...>) {
        (NDetail::TArgResolver<std::decay_t<Args>>::ExtractDep(
            std::get<Is>(Args_), MutableDependencies()), ...);
    }
 
    std::decay_t<F> Func_;
    StoredArgs Args_;
    std::unique_ptr<ResultType> Result_;
};
 
class TTask {
public:
    explicit TTask(std::shared_ptr<ITaskNode> node, TTaskScheduler* scheduler = nullptr)
        : Node_(std::move(node)), Scheduler_(scheduler) {}
 
    template <typename T>
    TFuture<T> GetFutureResult() {
        return TFuture<T>(Node_);
    }
 
    template <typename T>
    T GetResultSync() {
        Node_->EnsureExecuted();
        Node_->RethrowIfFailed();
        if constexpr (std::is_reference_v<T>) {
            using Raw = std::remove_reference_t<T>;
            return *static_cast<Raw*>(Node_->RawResult());
        } else {
            Node_->MarkResultMoved();
            return std::move(*static_cast<T*>(Node_->RawResult()));
        }
    }
 
    template <typename F>
    TTask Apply(F&& func);
 
    std::shared_ptr<ITaskNode> GetNode() const { return Node_; }
 
private:
    std::shared_ptr<ITaskNode> Node_;
    TTaskScheduler* Scheduler_;
};
 
template <typename T>
T TFuture<T>::Get() {
    if (Moved_) {
        throw std::runtime_error("TFuture::Get() called after move");
    }
    Moved_ = true;
    Node_->EnsureExecuted();
    Node_->RethrowIfFailed();
    T copy = *static_cast<T*>(Node_->RawResult());
    return copy;
}
 
template <typename T>
const T& TFuture<const T&>::Get() {
    Node_->EnsureExecuted();
    Node_->RethrowIfFailed();
    return *static_cast<const T*>(Node_->RawResult());
}
 
}  // namespace NScheduler
 