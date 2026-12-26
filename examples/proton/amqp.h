#ifndef EXAMPLES_PROTON_AMQP_H
#define EXAMPLES_PROTON_AMQP_H

#include <eventx/qpid_proton.h>

#include <proton/condition.h>
#include <proton/delivery.h>
#include <proton/disposition.h>
#include <proton/link.h>
#include <proton/message.h>
#include <proton/session.h>
#include <proton/terminus.h>

#include <stdint.h>
#include <stdio.h>

struct amqp_node;

typedef void (*amqp_node_send_cb)(struct amqp_node *node, uint64_t result, void *arg);
typedef void (*amqp_node_recv_cb)(struct amqp_node *node, const uint8_t *buf, size_t len, uint64_t *result, void *arg);

struct amqp_node *amqp_node_new(struct event_base *base);

void amqp_node_free(struct amqp_node *node);

void amqp_node_send(
    struct amqp_node *node, 
    const char *message,
    amqp_node_send_cb cb,
    void *arg);

void amqp_node_recv(
    struct amqp_node *node,
    amqp_node_recv_cb cb,
    void *arg);

#endif /* EXAMPLES_PROTON_AMQP_H */