### Start RabbitMQ

```bash
docker run -d \
--name rabbitmq4 \
-p 5672:5672 \
-p 15672:15672 \
-e RABBITMQ_DEFAULT_USER=user \
-e RABBITMQ_DEFAULT_PASS=my-secret-password \
rabbitmq:4-management
```