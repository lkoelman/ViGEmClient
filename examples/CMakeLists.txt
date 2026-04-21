add_executable(KeyboardAsGamepadExample
    KeyboardAsGamepadExample.cpp
)

target_compile_features(KeyboardAsGamepadExample PRIVATE cxx_std_17)

target_link_libraries(KeyboardAsGamepadExample PRIVATE
    ViGEmClient
    setupapi.lib
)
