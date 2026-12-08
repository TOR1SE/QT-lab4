add_executable(chatclient
    main.cpp
    clientwidget.cpp
    clientwidget.h
    chatclient.cpp
    chatclient.h
    heartbeatthread.cpp
    heartbeatthread.h
    protocol.h
)

target_link_libraries(chatclient PRIVATE Qt6::Core Qt6::Widgets Qt6::Network)

if(NON_ASCII_IN_BINARY)
    set_target_properties(chatclient PROPERTIES AUTOGEN_BUILD_DIR "${_autogen}_client")
endif()
