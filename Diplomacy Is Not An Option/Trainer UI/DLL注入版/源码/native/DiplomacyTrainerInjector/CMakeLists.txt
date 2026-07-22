add_executable(DiplomacyTrainerInjector
    src/main.cpp
)

target_include_directories(DiplomacyTrainerInjector PRIVATE
    include
    ../DiplomacyTrainerDll/include
)

target_compile_definitions(DiplomacyTrainerInjector PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

if(MINGW)
    target_link_options(DiplomacyTrainerInjector PRIVATE -municode -static -static-libgcc -static-libstdc++)
endif()

set_target_properties(DiplomacyTrainerInjector PROPERTIES OUTPUT_NAME DiplomacyTrainerInjector)

add_test(NAME diplomacy_injector_missing_dll
    COMMAND ${CMAKE_COMMAND}
        -D "INJECTOR_EXE=$<TARGET_FILE:DiplomacyTrainerInjector>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/injector_missing_dll.cmake"
)

add_executable(DiplomacyTrainerInjectionHost
    tests/test_host.cpp
)

target_compile_definitions(DiplomacyTrainerInjectionHost PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
set_target_properties(DiplomacyTrainerInjectionHost PROPERTIES OUTPUT_NAME "Diplomacy is Not an Option")

add_test(NAME diplomacy_injector_remote_host
    COMMAND ${CMAKE_COMMAND}
        -D "INJECTOR_EXE=$<TARGET_FILE:DiplomacyTrainerInjector>"
        -D "HOST_EXE=$<TARGET_FILE:DiplomacyTrainerInjectionHost>"
        -D "TRAINER_DLL=$<TARGET_FILE:DiplomacyTrainerDll>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/injector_remote_host.cmake"
)
