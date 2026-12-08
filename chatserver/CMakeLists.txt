add_executable(chatserver
    main.cpp
    serverwidget.cpp
    serverwidget.h
    tcpserver.cpp
    tcpserver.h
    clientconnection.cpp
    clientconnection.h
    protocol.h
)

target_link_libraries(chatserver PRIVATE Qt6::Core Qt6::Widgets Qt6::Network Qt6::Concurrent)

if(NON_ASCII_IN_BINARY)
    set_target_properties(chatserver PROPERTIES AUTOGEN_BUILD_DIR "${_autogen}_server")
endif()
