add_executable(chatdemo
    main.cpp
    ../chatserver/serverwidget.cpp
    ../chatserver/serverwidget.h
    ../chatserver/tcpserver.cpp
    ../chatserver/tcpserver.h
    ../chatserver/clientconnection.cpp
    ../chatserver/clientconnection.h
    ../chatserver/protocol.h
    ../chatclient/clientwidget.cpp
    ../chatclient/clientwidget.h
    ../chatclient/chatclient.cpp
    ../chatclient/chatclient.h
    ../chatclient/heartbeatthread.cpp
    ../chatclient/heartbeatthread.h
)

target_include_directories(chatdemo PRIVATE
    ../chatserver
    ../chatclient
)

target_link_libraries(chatdemo PRIVATE Qt6::Core Qt6::Widgets Qt6::Network)

if(NON_ASCII_IN_BINARY)
    set_target_properties(chatdemo PROPERTIES AUTOGEN_BUILD_DIR "${_autogen}_demo")
endif()
