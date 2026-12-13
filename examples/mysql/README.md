# MySQL Example

A simple `evmysql` demo

## About

This is a very simple HTTP logging client/server using MySQL to 
store log messages. The purpose of this demo is to demonstrate how 
MySQL integrates with an event loop, it does not reflect the exact 
usage in a production environment.

## Usage

This demo is easily run using docker and the local build system.

### Docker

The simplest way to set up the database is as a docker container. The 
following command was used:

```bash
docker run -d \
--name mysql-db \
-e MYSQL_ROOT_PASSWORD=root-secret-pw  \
-e MYSQL_DATABASE=app_db \
-e MYSQL_USER=app_user \
-e MYSQL_PASSWORD=user-secret-pw  \
-p 3306:3306  \
-v mysql_data:/var/lib/mysql \
mysql:latest
```

For brevity, the process of setting up the database table was not included 
in this demo, but a simple SQL command is sufficient:

```sql
CREATE TABLE app_db.logs (
    id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    content TEXT NOT NULL
);
```

None of these steps are required, but any deviations must be matched in the 
code.

### Server

Launch the server using `httplogd`:

```bash
ubuntu@maxtek:~/build$ ./examples/mysql/httplogd

```

### Client

The client is a simple CLI utility:

```bash
ubuntu@maxtek:~/build$ ./examples/mysql/httplog list
status: 200
body: ["1"]
ubuntu@maxtek:~/build$ ./examples/mysql/httplog read 1
status: 200
body: {"content":"This is a test message"}
ubuntu@maxtek:~/build$ ./examples/mysql/httplog create "this is another test message"
status: 200
body: (empty body)
ubuntu@maxtek:~/build$ ./examples/mysql/httplog list
status: 200
body: ["1","2"]
ubuntu@maxtek:~/build$ ./examples/mysql/httplog read 2
status: 200
body: {"content":"this is another test message"}
ubuntu@maxtek:~/build$ ./examples/mysql/httplog delete 1
status: 200
body: (empty body)
ubuntu@maxtek:~/build$ ./examples/mysql/httplog list
status: 200
body: ["2"]
```