#pragma once
 
#include <scheduler/task.hpp>
#include <scheduler/thread_pool.hpp>
 
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>
 
namespace NScheduler {
 
class TTaskScheduler {
public:
    template <typename F, typename... Args>
    TTask Add(F&& func, Args&&... args) {
        auto node = std::make_shared<TTaskNodeImpl<F, Args...>>(
            std::forward<F>(func), std::forward<Args>(args)...);
        Nodes_.push_back(node);
        return TTask(node, this);
    }
 
    void RegisterNode(std::shared_ptr<ITaskNode> node) {
        Nodes_.push_back(std::move(node));
    }
 
    void ExecuteAll() {
        auto order = TopologicalSort();
        for (auto& node : order) {
            node->Execute();
        }
    }
 
    void ExecuteAllAsync(size_t workerCount = 0) {
        DetectCycle();
        if (workerCount == 0) {
            workerCount = std::max(1u, std::thread::hardware_concurrency());
        }
        TThreadPool pool(workerCount);
        for (auto& node : Nodes_) {
            pool.Submit([&node] {
                for (auto& dep : node->Dependencies()) {
                    dep->WaitUntilReady();
                }
                node->Execute();
            });
        }
        pool.WaitAll();
    }
 
private:
    enum class EColor { White, Gray, Black };
 
    void DetectCycle() {
        std::unordered_map<ITaskNode*, EColor> color;
        for (auto& node : Nodes_) {
            color[node.get()] = EColor::White;
        }
        for (auto& node : Nodes_) {
            if (color[node.get()] == EColor::White) {
                DfsCheck(node.get(), color);
            }
        }
    }
 
    void DfsCheck(ITaskNode* node, std::unordered_map<ITaskNode*, EColor>& color) {
        color[node] = EColor::Gray;
        for (auto& dep : node->Dependencies()) {
            auto it = color.find(dep.get());
            if (it == color.end()) continue;
            if (it->second == EColor::Gray) {
                throw std::runtime_error("cycle detected in task graph");
            }
            if (it->second == EColor::White) {
                DfsCheck(dep.get(), color);
            }
        }
        color[node] = EColor::Black;
    }
 
    std::vector<std::shared_ptr<ITaskNode>> TopologicalSort() {
        DetectCycle();
        std::vector<std::shared_ptr<ITaskNode>> order;
        std::unordered_set<ITaskNode*> visited;
        for (auto& node : Nodes_) {
            TopoVisit(node, visited, order);
        }
        return order;
    }
 
    void TopoVisit(
        const std::shared_ptr<ITaskNode>& node,
        std::unordered_set<ITaskNode*>& visited,
        std::vector<std::shared_ptr<ITaskNode>>& order)
    {
        if (visited.count(node.get())) return;
        visited.insert(node.get());
        for (auto& dep : node->Dependencies()) {
            TopoVisit(dep, visited, order);
        }
        order.push_back(node);
    }
 
    std::vector<std::shared_ptr<ITaskNode>> Nodes_;
};
 
template <typename F>
TTask TTask::Apply(F&& func) {
    using ArgType = NDetail::FirstArgType<std::decay_t<F>>;
    using CleanArg = std::remove_cvref_t<ArgType>;
 
    std::shared_ptr<ITaskNode> newNode;
 
    if constexpr (std::is_lvalue_reference_v<ArgType> && std::is_const_v<std::remove_reference_t<ArgType>>) {
        auto future = GetFutureResult<const CleanArg&>();
        newNode = std::make_shared<TTaskNodeImpl<std::decay_t<F>, TFuture<const CleanArg&>>>(
            std::forward<F>(func), std::move(future));
    } else {
        auto future = GetFutureResult<CleanArg>();
        newNode = std::make_shared<TTaskNodeImpl<std::decay_t<F>, TFuture<CleanArg>>>(
            std::forward<F>(func), std::move(future));
    }
 
    if (Scheduler_) {
        Scheduler_->RegisterNode(newNode);
    }
 
    return TTask(newNode, Scheduler_);
}
 
}  // namespace NScheduler