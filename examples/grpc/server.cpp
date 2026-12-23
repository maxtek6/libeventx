#include <event2/event.h>
#include <event2/event_struct.h>

#include <event2/thread.h>

#include <eventx/grpc.h>

#include <service.grpc.pb.h>

#include <csignal>
#include <iostream>
#include <mutex>

class GreeterServiceImpl final : public example::Greeter::Service
{
public:
    grpc::Status SayHello(grpc::ServerContext* context, const example::HelloRequest* request, example::HelloReply* reply) override
    {
        const std::string &name = request->name();
        LogRequest(context->peer(), name);
        reply->set_message("Hello, " + name + "!");
        return grpc::Status::OK;
    }
private:
    static void LogRequest(const std::string &peer, const std::string &name)
    {
        static std::mutex mutex;
        std::lock_guard<std::mutex> lock(mutex);
        std::cerr << peer << ": " << name << std::endl;
    }
};

static void signal_callback(evutil_socket_t sig, short /*events*/, void *user_data)
{
    std::cerr << "Caught signal " << sig << ", exiting..." << std::endl;
    struct event_base *base = static_cast<struct event_base *>(user_data);
    event_base_loopbreak(base);
}

int main()
{
    evthread_use_pthreads();
    struct event sigint_event;
    struct event sigterm_event;
    GreeterServiceImpl service;
    std::unique_ptr<struct event_base, decltype(&event_base_free)> base(event_base_new(), &event_base_free);
    std::unique_ptr<grpc::Server> server;
    grpc::ServerBuilder builder;

    builder.SetEventEngine(evgrpc_event_engine_create(base.get()));
    builder.RegisterService(&service);
    builder.AddListeningPort("0.0.0.0:50051", grpc::InsecureServerCredentials());
    server = builder.BuildAndStart();

    event_assign(&sigint_event, base.get(), SIGINT, EV_SIGNAL | EV_PERSIST, signal_callback, base.get());
    event_assign(&sigterm_event, base.get(), SIGTERM, EV_SIGNAL | EV_PERSIST, signal_callback, base.get());

    event_base_dispatch(base.get());
    server->Shutdown();
    libevent_global_shutdown();
    return 0;
}