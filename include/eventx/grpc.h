#ifndef EVENTX_GRPC_H
#define EVENTX_GRPC_H

#include <event2/event.h>
#include <grpcpp/channel.h>
#include <grpcpp/grpcpp.h>

/**
 * @brief A scheduler interface to submit tasks for execution.
 * @note This is not allowable according to gRPC documentation, but 
 * it is necessary to work nicely with other libevent integrations.
 */
struct evgrpc_scheduler
{
    virtual ~evgrpc_scheduler() = default;
    virtual void Submit(absl::AnyInvocable<void()> closure) = 0;
    virtual void Submit(grpc_event_engine::experimental::EventEngine::Closure* closure) = 0;
};

struct evgrpc_event_engine : public ::grpc_event_engine::experimental::EventEngine
{
    using OnChannelCreated =
        absl::AnyInvocable<void(absl::StatusOr<std::shared_ptr<::grpc::Channel>>)>;

    virtual void CreateChannel(
        OnChannelCreated on_channel_created,
        const std::string &target, const std::shared_ptr<::grpc::ChannelCredentials>& creds,
        const grpc::ChannelArguments &args = ::grpc::ChannelArguments()) = 0;
};

std::shared_ptr<evgrpc_scheduler> evgrpc_scheduler_create(std::size_t ncpus = 0);

std::shared_ptr<evgrpc_event_engine> evgrpc_event_engine_create(struct event_base *base, const std::shared_ptr<evgrpc_scheduler> scheduler = evgrpc_scheduler_create());

#endif