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

#include <eventx/curl.h>
#include <stdio.h>

static size_t write_cb(char *data, size_t size, size_t nmemb, void *userp)
{
    (void)userp;
    // just dump everything to stdout
    return fwrite(data, 1, size * nmemb, stdout);
}

static void curl_cb(struct evcurl *handle, CURLMsg *msg, void *arg)
{
    (void)arg;
    // tell evcurl we are done with this message
    evcurl_seen(handle, msg);
    // free the handle
    curl_easy_cleanup(msg->easy_handle);
    // break the loop
    event_base_loopbreak(evcurl_get_base(handle));
}

int main()
{
    struct event_base *base;
    struct evcurl *handle;
    CURL *easy;
    
    // create a new event base, evcurl instance, and easy handle
    base = event_base_new();
    handle = evcurl_new(base, curl_cb, NULL);    
    easy = curl_easy_init();

    // set the URL and write callback for the easy handle
    curl_easy_setopt(easy, CURLOPT_URL, "https://example.com");
    curl_easy_setopt(easy, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(easy, CURLOPT_WRITEDATA, NULL);
    
    // attach our easy handle to the evcurl instance
    evcurl_submit(handle, easy);

    // start the loop
    event_base_dispatch(base);
    
    // cleanup after the loop exits
    evcurl_free(handle);
    event_base_free(base);
    return 0;
}