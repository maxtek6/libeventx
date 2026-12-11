# Libeventx

C/C++ extensions to use popular open source frameworks with Libevent

## About

One of the most difficult aspects of C and C++ development is managing 
asynchronous IO. There are many solutions that exist for this, but they 
are often provided as thin wrappers above the system API. As a result, 
it is challenging to integrate them with popular open source projects, 
which either create their own IO wrappers, or provide hooks to hijack 
their wire protocol, which may or may not play nicely with event driven 
IO. This project attempts to simplify this process, by creating a new 
Libevent interface for some of these projects. By using this interface, 
applications can be driven through a single event loop.

## Usage

TBD