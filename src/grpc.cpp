/*
 * Copyright 2026 Maxtek Consulting
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <eventx/grpc.h>

#include <grpc_internal.hpp>

#include <condition_variable>
#include <mutex>
#include <queue>
#include <thread>
#include <variant>

/**
 * This is probably the only part of the implementation that does not 
 * urgently need refactoring.
 */

class Threadpool : public evgrpc_scheduler
{
public:
    Threadpool(size_t threads)
    {
        const size_t count = (threads == 0 ? std::thread::hardware_concurrency() : threads);

        threads_.reserve(count);
        for (size_t i = 0; i < count; ++i)
        {
            threads_.emplace_back([this]()
                                    {
                Task task;
                while (NextTask(task))
                    RunTask(task); });
        }
    }
    ~Threadpool()
    {
        Shutdown();
    }
    void Submit(absl::AnyInvocable<void()> closure) override
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            tasks_.emplace(std::move(closure));
        }
        cv_.notify_one();
    }

    void Submit(Closure *closure) override
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            tasks_.emplace(closure);
        }
        cv_.notify_one();
    }

private:
    using Task = std::variant<absl::AnyInvocable<void()>, Closure *>;
    void Shutdown()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            while (!tasks_.empty())
                tasks_.pop();
        }
        running_ = false;
        cv_.notify_all();
    }

    bool NextTask(Task &task)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return !tasks_.empty() || !running_; });
        if (!running_)
            return false;
        task = std::move(tasks_.front());
        tasks_.pop();
        cv_.notify_one();
        return true;
    }

    void RunTask(Task &task)
    {
        std::visit([](auto &t)
                    {
            if constexpr (std::is_same_v<std::decay_t<decltype(t)>, absl::AnyInvocable<void()>>)
            {
                t();
            }
            else if constexpr (std::is_same_v<std::decay_t<decltype(t)>, Closure*>)
            {
                t->Run();
            } }, task);
    }

    bool running_ = true;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<Task> tasks_;
    std::vector<std::thread> threads_;
};

class EventEngineImpl : public evgrpc_event_engine
{
public:
    EventEngineImpl(struct event_base *base, const std::shared_ptr<evgrpc_scheduler> &executor) : base_(base),
                                                                                        executor_(executor),
                                                                                        timer_(NewTimer(base, executor)),
                                                                                        channel_factory_(NewAsyncChannelFactory(base, executor))
    {
    }
    ~EventEngineImpl() = default;

    absl::StatusOr<std::unique_ptr<IListener>> CreateListener(
        Listener::AcceptCallback on_accept,
        absl::AnyInvocable<void(absl::Status)> on_shutdown,
        const EndpointConfig & /*config*/,
        std::unique_ptr<MemoryAllocatorFactory> memory_allocator_factory) override
    {
        return NewListener(base_, executor_, std::move(on_accept), std::move(on_shutdown), std::move(memory_allocator_factory));
    }

    ConnectionHandle Connect(OnConnectCallback on_connect,
                                const ResolvedAddress &addr,
                                const EndpointConfig & /*args*/,
                                MemoryAllocator memory_allocator,
                                Duration timeout)
    {
        return timer_->StartConnect(std::move(on_connect), addr, std::move(memory_allocator), timeout);
    }

    absl::StatusOr<std::unique_ptr<IDNSResolver>> GetDNSResolver(
        const DNSResolver::ResolverOptions &options) override
    {
        return NewDNSResolver(base_, executor_);
    }

    bool IsWorkerThread() override
    {
        return false;
    }

    bool CancelConnect(ConnectionHandle handle) override
    {
        return timer_->Cancel(handle.keys);
    }

    void Run(Closure *closure) override
    {
        executor_->Submit(closure);
    }

    void Run(absl::AnyInvocable<void()> closure) override
    {
        executor_->Submit(std::move(closure));
    }

    TaskHandle RunAfter(Duration when, Closure *closure) override
    {
        return timer_->StartClosure(closure, when);
    }

    TaskHandle RunAfter(Duration when, absl::AnyInvocable<void()> closure) override
    {
        return timer_->StartClosure(std::move(closure), when);
    }

    bool Cancel(TaskHandle handle) override
    {
        return timer_->Cancel(handle.keys);
    }

    void CreateChannel(
        evgrpc_event_engine::OnChannelCreated on_channel_created,
        const ::grpc::string& target,
        const std::shared_ptr<::grpc::ChannelCredentials> &creds,
        const ::grpc::ChannelArguments& args) override
    {
        ::grpc::ChannelArguments newArgs(args);
        std::shared_ptr<grpc_event_engine::experimental::EventEngine> event_engine = shared_from_this();
        newArgs.SetPointerWithVtable(
            GRPC_ARG_EVENT_ENGINE,
            &event_engine,
            grpc_event_engine::experimental::grpc_event_engine_arg_vtable());
        channel_factory_->CreateChannel(std::move(on_channel_created), target, creds, newArgs);
    }

private:
    struct event_base *base_;
    std::shared_ptr<evgrpc_scheduler> executor_;
    std::unique_ptr<IAsyncChannelFactory> channel_factory_;
    std::unique_ptr<ITimer> timer_;
};

std::shared_ptr<evgrpc_scheduler> evgrpc_scheduler_create(std::size_t ncpus)
{
    return std::make_shared<Threadpool>(ncpus);
}

std::shared_ptr<evgrpc_event_engine> evgrpc_event_engine_create(struct event_base *base, const std::shared_ptr<evgrpc_scheduler> scheduler)
{
    return std::make_shared<EventEngineImpl>(base, scheduler);
}