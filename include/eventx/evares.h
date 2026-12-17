/*
 * Copyright (c) 2026 Maxtek Consulting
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