#ifndef EVENTX_EVARES_H
#define EVENTX_EVARES_H

#include <event2/event.h>
#include <ares.h>

#ifdef __cplusplus
extern "C" {
#endif

struct evares;

/**
 * Create a new evares instance.
 *
 * @param base The event base to use.
 * @param options The ares options. This can be NULL.
 * @param optmask The ares options mask. This can be 0 if options is set to NULL.
 * @return A new evares instance or NULL on failure.
 * @note The options will be overwritten to set the socket state callback.
 */
struct evares *evares_new(struct event_base *base, const struct ares_options *options, int optmask);

/**
 * Free an evares instance.
 *
 * @param ev The evares instance to free.
 */
void evares_free(struct evares *ev);

/**
 * Get the event base associated with an evares instance.
 *
 * @param ev The evares instance.
 * @return The event base.
 */
struct event_base *evares_get_base(struct evares *ev);

/**
 * Get the ares channel associated with an evares instance.
 *
 * @param ev The evares instance.
 * @return The ares channel.
 */
ares_channel_t *evares_get_channel(struct evares *ev);

#ifdef __cplusplus
}
#endif

#endif // EVENTX_EVARES_H