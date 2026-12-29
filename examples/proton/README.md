# Qpid Proton Example

AMQP 1.0 send/receive using RabbitMQ and Apache Qpid proton

## About

This example utilizes the AMQP 1.0 layering provided by RabbitMQ to 
send and receive messages. It uses a shared address in the form of a 
queue to create a point-to-point messaging system. Most of the helpful 
information will be in [`amqp.c`](amqp.c)

## Usage

This example assumes the message broker, sender, and receiver will 
all be running on the same machine.

### Docker

Start the RabbitMQ container using the following docker command:

```bash
docker run -d \
--name rabbitmq4 \
-p 5672:5672 \
-p 15672:15672 \
-e RABBITMQ_DEFAULT_USER=user \
-e RABBITMQ_DEFAULT_PASS=my-secret-password \
rabbitmq:4-management
```

Use the management console at `127.0.0.1:15672` to create a queue with 
the name `libeventx-example`.

### Send

Send a message:

```bash
ubuntu@maxtek:~/build$ ./examples/proton/send "testing queue"
Message accepted
```

### Recv

Receive a message:

```bash
ubuntu@maxtek:~/build$ ./examples/proton/recv
Received message: testing queue
```

The reciever will run until it receives `SIGINT`:

```bash
^Csignal received: 2
```