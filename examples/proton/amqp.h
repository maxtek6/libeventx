#ifndef EXAMPLES_PROTON_AMQP_H
#define EXAMPLES_PROTON_AMQP_H

#include <eventx/qpid_proton.h>
#include <proton/disposition.h>

#include <event2/event.h>
#include <event2/util.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct amqp_node;

typedef void (*amqp_node_send_cb)(struct amqp_node *node, uint64_t result, void *arg);
typedef void (*amqp_node_recv_cb)(struct amqp_node *node, const char *buf, size_t len, uint64_t *result, void *arg);
typedef void (*amqp_node_done_cb)(struct amqp_node *node, void *arg);

struct amqp_node *amqp_node_new(
    struct event_base *base,
    amqp_node_done_cb done_cb,
    void *arg);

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

void amqp_node_done(struct amqp_node *node);

#endif /* EXAMPLES_PROTON_AMQP_H */