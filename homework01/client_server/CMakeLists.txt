project(client_server)

add_library(network_lib STATIC
    tcp_socket.cpp
    tcp_client.cpp
    tcp_server.cpp
)

target_include_directories(network_lib PUBLIC
    ${CMAKE_SOURCE_DIR}/include
)

if (WIN32)
    target_link_libraries(network_lib PUBLIC ws2_32)
endif()

add_executable(server
    server.cpp
)

target_link_libraries(server PRIVATE network_lib)

add_executable(client
    client.cpp
)

target_link_libraries(client PRIVATE network_lib)