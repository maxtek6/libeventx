# cURL Example

Fetch `https://example.com` using cURL and libevent

## About

One of the simplest examples, this is just a client that 
makes a `GET` call to `https://example.com` and prints the 
body to `stdout`.

## Usage

This client can be run from any machine with internet access.

### Client

Run the client from the command line:

```bash
ubuntu@maxtek:~/build$ ./examples/curl/client
<!doctype html><html lang=en><head><meta charset=utf-8><link rel=icon href=data:,><meta name=viewport content="width=device-width,initial-scale=1"><title>Example Domain</title><style>html{color-scheme:light dark;background:light-dark(#eee,#222)}body{font:16px/1.6 system-ui,sans-serif;max-width:26em;margin:auto;padding:25vh 2em 2em;text-align:center}</style></head><body><p>This domain is for use in documentation examples without needing permission. This is not a service; avoid relying on it for testing and monitoring purposes.</p><script src=/s.js></script></body></html
```

The code could be changed to target any URL. The main goal of this example is 
to show how easy it is to use cURL and libevent together.