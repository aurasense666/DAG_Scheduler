#pragma once
 
#include <memory>
#include <stdexcept>
 
namespace NScheduler {
 
class ITaskNode;
 
template <typename T>
class TFuture {
public:
    explicit TFuture(std::shared_ptr<ITaskNode> node)
        : Node_(std::move(node)), Moved_(false) {}
 
    T Get();
 
    std::shared_ptr<ITaskNode> GetNode() const { return Node_; }
    bool WasMoved() const { return Moved_; }
 
private:
    std::shared_ptr<ITaskNode> Node_;
    bool Moved_;
};
 
template <typename T>
class TFuture<const T&> {
public:
    explicit TFuture(std::shared_ptr<ITaskNode> node)
        : Node_(std::move(node)) {}
 
    const T& Get();
 
    std::shared_ptr<ITaskNode> GetNode() const { return Node_; }
    bool WasMoved() const { return false; }
 
private:
    std::shared_ptr<ITaskNode> Node_;
};
 
}  // namespace NScheduler
 