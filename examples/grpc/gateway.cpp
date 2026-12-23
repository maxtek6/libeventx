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

#include <functional>

#include <event2/event.h>
#include <event2/http.h>
#include <event2/thread.h>

#include <eventx/grpc.h>
#include <eventx/yyjson.h>

#include <service.grpc.pb.h>

class HTTPHandler : public std::enable_shared_from_this<HTTPHandler>
{
public:
    HTTPHandler(struct evhttp_request *req)
        : req_(req)
    {
    }
    void StartRequest(example::Greeter::Stub* stub)
    {
        if (evhttp_request_get_command(req_) == EVHTTP_REQ_POST)
        {
            struct evbuffer *body = evhttp_request_get_input_buffer(req_);
            yyjson_doc *json = evbuffer_yyjson_read(body, 0, nullptr, nullptr);
            yyjson_val *root = yyjson_doc_get_root(json);
            request_.set_name(yyjson_get_str(yyjson_obj_get(root, "name")));
            auto self = shared_from_this();
            stub->async()->SayHello(&context_, &request_, &reply_, [self](grpc::Status status) 
            {
                self->OnRequestComplete(status);
            });
        }
        else
        {
            evhttp_send_error(req_, HTTP_BADMETHOD, nullptr);
        }
    }
private:
    void OnRequestComplete(grpc::Status status)
    {
        if (status.ok())
        {
            struct evbuffer *body = evhttp_request_get_output_buffer(req_);
            yyjson_mut_doc *json = yyjson_mut_doc_new(nullptr);
            yyjson_mut_val *root = yyjson_mut_obj(json);
            yyjson_mut_doc_set_root(json, root);
            yyjson_mut_obj_add_str(json, root, "message", reply_.message().c_str());
            evbuffer_yyjson_mut_write(body, json, 0, nullptr, nullptr);
            evhttp_send_reply(req_, 200, "OK", nullptr);
            yyjson_mut_doc_free(json);
        }
        else
        {
            evhttp_send_reply(req_, 500, "Internal Server Error", nullptr);
        }
    }
    struct evhttp_request *req_;
    grpc::ClientContext context_;
    example::HelloRequest request_;
    example::HelloReply reply_;
};


static void on_http_request(struct evhttp_request *req, void *arg)
{
    example::Greeter::Stub* stub = static_cast<example::Greeter::Stub*>(arg);
    std::shared_ptr<HTTPHandler> handler = std::make_shared<HTTPHandler>(req);
    handler->StartRequest(stub);
}

static void on_channel_created(
    absl::StatusOr<std::shared_ptr<grpc::Channel>> status_or_channel,
    struct event_base *base,
    struct evhttp *http,
    std::unique_ptr<example::Greeter::Stub>& stub)
{
    if (status_or_channel.ok()) 
    {
        stub = std::move(example::Greeter::NewStub(status_or_channel.value()));
        evhttp_set_cb(http, "/hello", on_http_request, stub.get());
    }
    else
    {
        event_base_loopbreak(base);
    }
}

int main()
{
    evthread_use_pthreads();
    std::unique_ptr<struct event_base, decltype(&event_base_free)> base(event_base_new(), &event_base_free);
    std::unique_ptr<struct evhttp, decltype(&evhttp_free)> http(evhttp_new(base.get()), &evhttp_free);
    std::unique_ptr<example::Greeter::Stub> stub;
    std::shared_ptr<evgrpc_event_engine> engine;

    if(evhttp_bind_socket(http.get(), "0.0.0.0", 8080) == 0)
    {
        engine = evgrpc_event_engine_create(base.get());
        engine->CreateChannel(
            std::bind(on_channel_created, std::placeholders::_1, base.get(), http.get(), std::ref(stub)), 
            "127.0.0.1:50051", grpc::InsecureChannelCredentials());
        event_base_dispatch(base.get());
    }
    libevent_global_shutdown();
    return 0;
}