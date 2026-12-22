#ifndef AMQPX_H
#define AMQPX_H

#include <rabbitmq-c/amqp.h>
#include <rabbitmq-c/framing.h>

struct amqpx_connection;

struct amqpx_vtable
{
    void (*state_cb)(struct amqpx_connection *conn, amqp_connection_state_t state, void *arg);
};



#endif