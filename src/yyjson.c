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

#include <eventx/yyjson.h>

static void _evbuffer_ref_cleanup(const void *buf, size_t len, void *arg)
{ 
    const yyjson_alc *alc = (const yyjson_alc *)arg;
    if (alc)
    {
        alc->free(alc->ctx, (void*)buf);
    }
    else
    {
        free((void *)buf);
    }
}

yyjson_doc *evbuffer_yyjson_read(struct evbuffer *buf, yyjson_read_flag flg, 
                                 const yyjson_alc *alc, yyjson_read_err *err)
{
    const size_t len = evbuffer_get_length(buf);
    const char *data = evbuffer_pullup(buf, len);
    yyjson_doc *result = yyjson_read_opts((char*)data, len, flg, alc, err);
    if (result)
        evbuffer_drain(buf, len);
    return result;
}


struct evbuffer *evbuffer_yyjson_mut_write(struct evbuffer *buf, yyjson_mut_doc *doc, 
                                           yyjson_write_flag flg, const yyjson_alc *alc,
                                           yyjson_write_err *err)
{
    struct evbuffer *result = buf;
    if (!buf)
        buf = evbuffer_new();
    size_t len;
    char *data = yyjson_mut_write_opts(doc, flg, alc, &len, err);
    evbuffer_add_reference(buf, data, len, _evbuffer_ref_cleanup, (void *)alc);
    return buf;
}
