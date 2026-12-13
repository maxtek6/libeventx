#ifndef EVENTX_YYJSON_H
#define EVENTX_YYJSON_H

#include <event2/buffer.h>
#include <yyjson.h>

#ifdef __cplusplus
extern "C" {
#endif

yyjson_doc *evbuffer_yyjson_read(struct evbuffer *buf, yyjson_read_flag flg, 
                                 const yyjson_alc *alc, yyjson_read_err *err);


struct evbuffer *evbuffer_yyjson_mut_write(struct evbuffer *buf, yyjson_mut_doc *doc, 
                                           yyjson_write_flag flg, const yyjson_alc *alc,
                                           yyjson_write_err *err);

#ifdef __cplusplus
}
#endif

#endif // EVENTX_YYJSON_H