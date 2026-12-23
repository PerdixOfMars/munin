add_executable(edit_models main.cpp)
target_link_libraries(edit_models PRIVATE
    KazDragon::munin KazDragon::terminalpp KazDragon::consolepp
    Boost::boost Threads::Threads)
target_compile_definitions(edit_models PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:NOMINMAX>
    $<$<CXX_COMPILER_ID:MSVC>:_WIN32_WINNT=0x0A00>)
