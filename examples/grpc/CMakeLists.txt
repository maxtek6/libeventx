add_library(service_proto_generated OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/service.proto)
target_include_directories(service_proto_generated INTERFACE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(service_proto_generated PUBLIC protobuf::libprotobuf gRPC::grpc++)

protobuf_generate(TARGET service_proto_generated)

protobuf_generate(
    TARGET service_proto_generated
    LANGUAGE grpc
    PLUGIN "protoc-gen-grpc=$<TARGET_FILE:gRPC::grpc_cpp_plugin>"
    GENERATE_EXTENSIONS .grpc.pb.h .grpc.pb.cc)

add_executable(hello ${CMAKE_CURRENT_SOURCE_DIR}/client.c)
target_link_libraries(hello PRIVATE eventx_yyjson libevent::core libevent::extra)

add_executable(hellohttp ${CMAKE_CURRENT_SOURCE_DIR}/gateway.cpp)
target_link_libraries(hellohttp PRIVATE service_proto_generated eventx_grpc eventx_yyjson)

add_executable(hellogrpc ${CMAKE_CURRENT_SOURCE_DIR}/server.cpp)
target_link_libraries(hellogrpc PRIVATE service_proto_generated eventx_grpc)
