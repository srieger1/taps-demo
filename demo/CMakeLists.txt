add_executable(echo_server echo_server.c)
target_link_libraries(echo_server PRIVATE CTaps)

add_executable(echo_client echo_client.c)
target_link_libraries(echo_client PRIVATE CTaps)
