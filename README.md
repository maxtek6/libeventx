# Libeventx

C/C++ extensions to use popular open source frameworks with Libevent

## About

One of the most difficult aspects of C and C++ development is managing 
nonblocking IO. There are many solutions that exist for this, but they 
are often provided as thin wrappers above the system API. As a result, 
it is challenging to integrate them with popular open source projects, 
which either create their own IO wrappers, or provide hooks to hijack 
their wire protocol, which may or may not play nicely with event driven 
IO. This project attempts to simplify this process, by creating a new 
Libevent interface for some of these projects. By using this interface, 
applications can be driven through a single event loop.

## Integrations

The following extensions have been successfully implemented in this project:

+ `mysql` - async event wrapper for `MYSQL` handles and connection pool.
+ `c-ares` - implemented `event_base` driven socket state machine for 
`ares_channel_t`.
+ `grpc` - added implementation of `EventEngine` interface to process gRCP 
IO from an `event_base`.
+ `qpid_proton` - created `bufferevent` based `pn_connection_driver_t` to 
send and receive AMQP 1.0 messages.
+ `cURL` - wrapped `CURLM` to use the `event_base` to drive socket and 
timeout operations for `CURL` handles.

## Usage

The best way to import this project is probably to use a `vcpkg` overlay 
port. Most of these extensions can also be added to a project by copying 
their `*.h`/`*.c` files, but that might be less appealing since they need 
to be added to another build system.

To learn more about how a specific extension can be used, check out the 
[`examples`](examples).

## Contributions

This project is open source, help is always appreciated.

### Issues

Bug reports, feature requests, and everything else will be addressed on a 
case by case basis, depending on their complexity and the needs of projects 
that use on them.

### Pull Requests

Pull requests can be made in one of two forms:

1. Fixes/optimizations - patches to an optimization to fix a vulnerability 
or performance bottleneck are generally accepted as long as they leave the 
existing public APIs intact. These changes should be restricted to a single 
extension.

2. New extensions - support for new frameworks can be added, but will carry 
the added responsibility of integrating with the build system. Generally, 
the bare minimum requirement is that any dependencies must be imported and 
built using `vcpkg`. Well documented headers and a simple example will also 
make a proposed extension more attractive.

### AI Policy

There is no policy requiring/forbidding AI usage in contributions. Issues 
reported by humans will be prioritized. Pull requests can be made with code 
from any original source, but authors will be expected to understand the 
code they are submitting, as it will be reviewed by a human.

This project was developed with some assistance from copilot autocomplete 
and some design decisions were discussed with chatbots, but it is otherwise 
developed by humans who enjoy writing code. 