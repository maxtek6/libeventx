# c-ares Example

A simple resolver for IPv4 addresses.

## About

This demo serves as an extremely simplified version of the resolver 
implementation that gRPC will rely on for its event engine. It also 
demonstrates how cleanly libevent can integrate with c-ares, as the 
demo is almost exclusively c-ares API calls, with the event loop only 
being used on startup and exit.

## Usage

The resolver is a command line utility that will resolve each hostname 
that is passed as an argument. The usage is as follows:

```bash
resolver HOSTNAME [HOSTNAMES]
```

At least one hostname must be specified. Some example output:

```bash
ubuntu@maxtek:~/build$ ./examples/ares/resolver google.com github.com
Hostname: google.com
Resolved IP: 64.233.176.113
Resolved IP: 64.233.176.101
Resolved IP: 64.233.176.138
Resolved IP: 64.233.176.102
Resolved IP: 64.233.176.100
Resolved IP: 64.233.176.139
Hostname: github.com
Resolved IP: 140.82.114.4
```

The results are printed in order after the loop is broken because the 
`ares_getaddrinfo` callback is not a suitable place to call `printf`, 
but `strace` or some other system tool can be used to verify the IO is 
truly asynchronous during resolution.