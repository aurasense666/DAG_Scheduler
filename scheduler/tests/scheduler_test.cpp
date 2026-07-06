#include <gtest/gtest.h>
#include <scheduler/task_scheduler.hpp>
 
#include <chrono>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
 
using namespace NScheduler;
 
TEST(Add, TaskWithoutArguments_ReturnsValue) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([] { return 42; });
    scheduler.ExecuteAll();
    EXPECT_EQ(task.GetResultSync<int>(), 42);
}
 
TEST(Add, TaskWithOneArgument_DoublesInput) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([](int x) { return x * 2; }, 21);
    scheduler.ExecuteAll();
    EXPECT_EQ(task.GetResultSync<int>(), 42);
}
 
TEST(Add, TaskWithThreeArguments_SumsAll) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([](int a, int b, int c) { return a + b + c; }, 1, 2, 3);
    scheduler.ExecuteAll();
    EXPECT_EQ(task.GetResultSync<int>(), 6);
}
 
TEST(Add, TaskWithStringArguments_ConcatenatesThem) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add(
        [](const std::string& a, const std::string& b) { return a + b; },
        std::string("hello "), std::string("world"));
    scheduler.ExecuteAll();
    EXPECT_EQ(task.GetResultSync<std::string>(), "hello world");
}
 
TEST(ExecuteAll, MultipleIndependentTasks_AllExecuted) {
    TTaskScheduler scheduler;
    auto t1 = scheduler.Add([] { return 10; });
    auto t2 = scheduler.Add([] { return 20; });
    auto t3 = scheduler.Add([](int x) { return x + 1; }, 99);
    scheduler.ExecuteAll();
    EXPECT_EQ(t1.GetResultSync<int>(), 10);
    EXPECT_EQ(t2.GetResultSync<int>(), 20);
    EXPECT_EQ(t3.GetResultSync<int>(), 100);
}
 
TEST(GetResultSync, CalledWithoutExecuteAll_ExecutesLazily) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([] { return 42; });
    EXPECT_EQ(task.GetResultSync<int>(), 42);
}
 
TEST(GetResultSync, LazyExecution_OnlyExecutesDependencies) {
    int counter = 0;
    TTaskScheduler scheduler;
    auto a = scheduler.Add([&counter] { ++counter; return 1; });
    auto b = scheduler.Add([&counter] { ++counter; return 2; });
    EXPECT_EQ(a.GetResultSync<int>(), 1);
    EXPECT_EQ(counter, 1);
}
 
TEST(GetResultSync, MoveType_SecondCallThrowsException) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([] { return std::string("once"); });
    scheduler.ExecuteAll();
    EXPECT_EQ(task.GetResultSync<std::string>(), "once");
    EXPECT_THROW(task.GetResultSync<std::string>(), std::runtime_error);
}
 
TEST(GetResultSync, ConstRefType_MultipleCallsSucceed) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([] { return 42; });
    scheduler.ExecuteAll();
    EXPECT_EQ((task.GetResultSync<const int&>()), 42);
    EXPECT_EQ((task.GetResultSync<const int&>()), 42);
    EXPECT_EQ((task.GetResultSync<const int&>()), 42);
}
 
TEST(FutureMove, GetCalledOnce_ReturnsValue) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([] { return std::string("data"); });
    auto future = task.GetFutureResult<std::string>();
    scheduler.ExecuteAll();
    EXPECT_EQ(future.Get(), "data");
}
 
TEST(FutureMove, GetCalledTwice_ThrowsException) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([] { return std::string("data"); });
    auto future = task.GetFutureResult<std::string>();
    scheduler.ExecuteAll();
    future.Get();
    EXPECT_THROW(future.Get(), std::runtime_error);
}
 
TEST(FutureRef, MultipleGets_AllReturnSameValue) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([] { return 42; });
    auto f1 = task.GetFutureResult<const int&>();
    auto f2 = task.GetFutureResult<const int&>();
    scheduler.ExecuteAll();
    EXPECT_EQ(f1.Get(), 42);
    EXPECT_EQ(f2.Get(), 42);
    EXPECT_EQ(f1.Get(), 42);
}
 
TEST(FutureRef, MoveAfterRef_RefStillValid) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([] { return std::string("important"); });
    auto ref = task.GetFutureResult<const std::string&>();
    auto mov = task.GetFutureResult<std::string>();
    scheduler.ExecuteAll();
    EXPECT_EQ(ref.Get(), "important");
    std::string moved = mov.Get();
    EXPECT_EQ(moved, "important");
    EXPECT_EQ(ref.Get(), "important");
}
 
TEST(Dependencies, TwoTaskChain_SecondReceivesFirstResult) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 10; });
    auto b = scheduler.Add(
        [](int x) { return x + 5; },
        a.GetFutureResult<int>());
    scheduler.ExecuteAll();
    EXPECT_EQ(b.GetResultSync<int>(), 15);
}
 
TEST(Dependencies, ChainWithConstRef_PassesByReference) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 10; });
    auto b = scheduler.Add(
        [](const int& x) { return x * 3; },
        a.GetFutureResult<const int&>());
    scheduler.ExecuteAll();
    EXPECT_EQ(b.GetResultSync<int>(), 30);
}
 
TEST(Dependencies, DiamondShape_AllPathsResolveCorrectly) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 10; });
    auto b = scheduler.Add(
        [](const int& x) { return x * 2; },
        a.GetFutureResult<const int&>());
    auto c = scheduler.Add(
        [](const int& x) { return x * 3; },
        a.GetFutureResult<const int&>());
    auto d = scheduler.Add(
        [](int x, int y) { return x + y; },
        b.GetFutureResult<int>(),
        c.GetFutureResult<int>());
    scheduler.ExecuteAll();
    EXPECT_EQ(d.GetResultSync<int>(), 50);
}
 
TEST(Dependencies, ThreeStepChain_ExecutesInOrder) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 1; });
    auto b = scheduler.Add(
        [](int x) { return x + 10; },
        a.GetFutureResult<int>());
    auto c = scheduler.Add(
        [](int x) { return x * 2; },
        b.GetFutureResult<int>());
    scheduler.ExecuteAll();
    EXPECT_EQ(c.GetResultSync<int>(), 22);
}
 
TEST(Dependencies, MoveVectorBetweenTasks_DataTransferred) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] {
        return std::vector<int>{1, 2, 3, 4, 5};
    });
    auto b = scheduler.Add(
        [](std::vector<int> v) {
            int sum = 0;
            for (int x : v) sum += x;
            return sum;
        },
        a.GetFutureResult<std::vector<int>>());
    scheduler.ExecuteAll();
    EXPECT_EQ(b.GetResultSync<int>(), 15);
}
 
TEST(Dependencies, RefAndMoveSameSource_BothWorkCorrectly) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] {
        std::unordered_map<int, int> m;
        m[1] = 10;
        m[2] = 20;
        return m;
    });
 
    auto b = scheduler.Add(
        [](const std::unordered_map<int, int>& m) {
            return static_cast<int>(m.size());
        },
        a.GetFutureResult<const std::unordered_map<int, int>&>());
 
    auto c = scheduler.Add(
        [](std::unordered_map<int, int> m) {
            int sum = 0;
            for (auto& [k, v] : m) sum += v;
            return sum;
        },
        a.GetFutureResult<std::unordered_map<int, int>>());
 
    scheduler.ExecuteAll();
    EXPECT_EQ(b.GetResultSync<int>(), 2);
    EXPECT_EQ(c.GetResultSync<int>(), 30);
}
 
TEST(Apply, SingleArgLambda_TransformsResult) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 10; });
    auto b = a.Apply([](int x) { return x * 3; });
    scheduler.ExecuteAll();
    EXPECT_EQ(b.GetResultSync<int>(), 30);
}
 
TEST(Apply, ConstRefArgLambda_ReadsWithoutMove) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return std::string("hello"); });
    auto b = a.Apply([](const std::string& s) { return s.size(); });
    scheduler.ExecuteAll();
    EXPECT_EQ(b.GetResultSync<size_t>(), 5u);
}
 
TEST(Apply, ValueArgLambda_MovesResult) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return std::vector<int>{1, 2, 3}; });
    auto b = a.Apply([](std::vector<int> v) {
        v.push_back(4);
        return v;
    });
    scheduler.ExecuteAll();
    auto result = b.GetResultSync<std::vector<int>>();
    EXPECT_EQ(result.size(), 4u);
}
 
TEST(Apply, ChainedThreeTimes_AllTransformationsApplied) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 1; });
    auto b = a.Apply([](int x) { return x + 10; });
    auto c = b.Apply([](int x) { return x * 2; });
    scheduler.ExecuteAll();
    EXPECT_EQ(c.GetResultSync<int>(), 22);
}
 
TEST(Apply, NodeRegisteredInScheduler_ExecuteAllRunsIt) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 5; });
    auto b = a.Apply([](int x) { return x * 2; });
    scheduler.ExecuteAll();
    EXPECT_EQ(b.GetResultSync<int>(), 10);
}
 
struct Calculator {
    int Multiply(int a, int b) { return a * b; }
    int Add(int a, int b) const { return a + b; }
};
 
TEST(MemberFunction, NonConstMethod_CalledCorrectly) {
    TTaskScheduler scheduler;
    Calculator calc;
    auto task = scheduler.Add(&Calculator::Multiply, &calc, 6, 7);
    scheduler.ExecuteAll();
    EXPECT_EQ(task.GetResultSync<int>(), 42);
}
 
TEST(MemberFunction, ConstMethod_CalledCorrectly) {
    TTaskScheduler scheduler;
    Calculator calc;
    auto task = scheduler.Add(&Calculator::Add, &calc, 10, 20);
    scheduler.ExecuteAll();
    EXPECT_EQ(task.GetResultSync<int>(), 30);
}
 
TEST(MemberFunction, WithFutureDependencies_ReceivesResults) {
    TTaskScheduler scheduler;
    Calculator calc;
    auto a = scheduler.Add([] { return 6; });
    auto b = scheduler.Add([] { return 7; });
    auto task = scheduler.Add(
        &Calculator::Multiply, &calc,
        a.GetFutureResult<int>(),
        b.GetFutureResult<int>());
    scheduler.ExecuteAll();
    EXPECT_EQ(task.GetResultSync<int>(), 42);
}
 
TEST(ExceptionHandling, TaskThrows_GetResultSyncRethrows) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([]() -> int {
        throw std::runtime_error("task failed");
    });
    scheduler.ExecuteAll();
    EXPECT_THROW(task.GetResultSync<int>(), std::runtime_error);
}
 
TEST(ExceptionHandling, TaskThrows_FutureGetRethrows) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([]() -> int {
        throw std::runtime_error("boom");
    });
    auto future = task.GetFutureResult<int>();
    scheduler.ExecuteAll();
    EXPECT_THROW(future.Get(), std::runtime_error);
}
 
TEST(ExceptionHandling, DependencyThrows_DependentTaskRethrows) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([]() -> int {
        throw std::runtime_error("a failed");
    });
    auto b = scheduler.Add(
        [](int x) { return x + 1; },
        a.GetFutureResult<int>());
    scheduler.ExecuteAll();
    EXPECT_THROW(b.GetResultSync<int>(), std::runtime_error);
}
 
TEST(AsyncExecuteAll, TwoIndependentTasks_BothExecuted) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 1; });
    auto b = scheduler.Add([] { return 2; });
    auto c = scheduler.Add(
        [](int x, int y) { return x + y; },
        a.GetFutureResult<int>(),
        b.GetFutureResult<int>());
    scheduler.ExecuteAllAsync(4);
    EXPECT_EQ(c.GetResultSync<int>(), 3);
}
 
TEST(AsyncExecuteAll, DiamondDependency_ResolvedCorrectly) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 100; });
    auto b = scheduler.Add(
        [](const int& x) { return x + 10; },
        a.GetFutureResult<const int&>());
    auto c = scheduler.Add(
        [](const int& x) { return x + 20; },
        a.GetFutureResult<const int&>());
    auto d = scheduler.Add(
        [](int x, int y) { return x + y; },
        b.GetFutureResult<int>(),
        c.GetFutureResult<int>());
    scheduler.ExecuteAllAsync(2);
    EXPECT_EQ(d.GetResultSync<int>(), 230);
}
 
TEST(AsyncExecuteAll, HundredIndependentTasks_AllReturnCorrectValues) {
    TTaskScheduler scheduler;
    std::vector<TTask> tasks;
    for (int i = 0; i < 100; ++i) {
        tasks.push_back(scheduler.Add([i] { return i * i; }));
    }
    scheduler.ExecuteAllAsync(8);
    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(tasks[i].GetResultSync<int>(), i * i);
    }
}
 
TEST(AsyncExecuteAll, ThreeStepChain_ExecutesInOrder) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] { return 1; });
    auto b = scheduler.Add(
        [](int x) { return x + 10; },
        a.GetFutureResult<int>());
    auto c = scheduler.Add(
        [](int x) { return x * 2; },
        b.GetFutureResult<int>());
    scheduler.ExecuteAllAsync(4);
    EXPECT_EQ(c.GetResultSync<int>(), 22);
}
 
TEST(AsyncExecuteAll, IndependentTasks_RunInParallel) {
    TTaskScheduler scheduler;
    auto a = scheduler.Add([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        return 1;
    });
    auto b = scheduler.Add([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        return 2;
    });
    auto c = scheduler.Add(
        [](int x, int y) { return x + y; },
        a.GetFutureResult<int>(),
        b.GetFutureResult<int>());
 
    auto start = std::chrono::steady_clock::now();
    scheduler.ExecuteAllAsync(4);
    auto elapsed = std::chrono::steady_clock::now() - start;
 
    EXPECT_EQ(c.GetResultSync<int>(), 3);
    EXPECT_LT(elapsed, std::chrono::milliseconds(180));
}
 
TEST(AsyncExecuteAll, TaskThrows_ExceptionPreserved) {
    TTaskScheduler scheduler;
    auto task = scheduler.Add([]() -> int {
        throw std::runtime_error("async fail");
    });
    scheduler.ExecuteAllAsync(2);
    EXPECT_THROW(task.GetResultSync<int>(), std::runtime_error);
}