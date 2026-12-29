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

#ifndef EVENTX_QPID_PROTON_H
#define EVENTX_QPID_PROTON_H

#include <event2/bufferevent.h>

#include <proton/connection.h>
#include <proton/event.h>
#include <proton/transport.h>

#ifdef __cplusplus
extern "C" {
#endif


/**
 * @brief Opaque structure representing an evproton instance.
 */
struct evproton;

/**
 * @brief Callback type for handling Proton events.
 * @param ep The evproton instance.
 * @param event The Proton event. This is invalidated after the callback returns.
 * @param arg User-defined argument passed to the callback.
 * @note This callback may be invoked one or more times on a single loop iteration. It 
 * is therefore advisable to keep heavy processing outside of this callback. The event 
 * cannot be referenced after the callback returns, so grab any relevant information a 
 * worker thread may need.
 */
typedef void (*evproton_cb)(struct evproton *ep, pn_event_t *event, void *arg);

/**
 * @brief Create a new evproton instance.
 * @param bev The bufferevent to associate with evproton.
 * @param event_cb The callback to handle Proton events.
 * @param arg User-defined argument passed to the callback.
 * @return A pointer to the newly created evproton instance, or NULL on failure.
 * @note The returned evproton instance must be freed using evproton_free() when no longer 
 * needed. The associated bufferevent will not be freed. The read and write callbacks will 
 * be replaced by evproton, but the event callback will remain intact.
 */
struct evproton *evproton_new(struct bufferevent *bev, evproton_cb event_cb, void *arg);

/**
 * @brief Free an evproton instance.
 * @param ep The evproton instance to free.
 * @note This only frees the evproton instance and its internal resources, including the 
 * pn_connection_driver_t. This will invalidate any pn_* functions called on the connection 
 * or transport.
 */
void evproton_free(struct evproton *ep);

/**
 * @brief Get the bufferevent associated with an evproton instance.
 * @param ep The evproton instance.
 * @return The associated bufferevent.
 */
struct bufferevent *evproton_get_bufferevent(struct evproton *ep);

/**
 * @brief Get the Proton connection associated with an evproton instance.
 * @param ep The evproton instance.
 * @return The associated pn_connection_t.
 */
pn_connection_t *evproton_get_connection(struct evproton *ep);

/**
 * @brief Get the Proton transport associated with an evproton instance.
 * @param ep The evproton instance.
 * @return The associated pn_transport_t.
 */
pn_transport_t *evproton_get_transport(struct evproton *ep);

#ifdef __cplusplus
}
#endif

#endif // EVENTX_QPID_PROTON_H