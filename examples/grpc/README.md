# gRPC Example

HTTP to gRPC example

## About

This is a basic "hello world" style greeter service that demonstrates 
how to pass data between HTTP and gRPC, illustrated by the following:

```mermaid
flowchart LR
    A["HTTP Client"]
    B["HTTP/gRPC Gateway"]
    C["gRPC Server"]
    A --> |"#lbrace;#quot;name#quot; : #quot;John#quot; #rbrace;"| B --> |HelloRequest| C
    C --> |HelloReply| B --> |"#lbrace;#quot;message#quot; : #quot;Hello, John!#quot; #rbrace;"| A
```

This specific example includes only one gRPC service for the sake of 
simplicity, but this same approach could be used to create an REST API 
backed by gRPC microservices.

## Usage
