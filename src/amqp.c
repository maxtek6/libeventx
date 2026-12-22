#include <eventx/amqp.h>

struct evamqp_frame
{
    amqp_frame_t frame;
    struct evbuffer *payload;
    size_t refcount;
};

enum evamqp_read_state
{
    EVAMQP_READ_STATE_HEADER,
    EVAMQP_READ_STATE_PAYLOAD,
    EVAMQP_READ_STATE_COMPLETE,
};

struct evamqp_reader
{

};