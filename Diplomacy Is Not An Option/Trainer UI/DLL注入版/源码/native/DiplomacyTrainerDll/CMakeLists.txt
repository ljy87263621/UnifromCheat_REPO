set(DIPLOMACY_EMBEDDED_BRIDGE_PAYLOAD_SOURCE src/embedded_bridge_payload_empty.cpp)
if(DIPLOMACY_EMBEDDED_BRIDGE_SOURCE)
    set(DIPLOMACY_EMBEDDED_BRIDGE_PAYLOAD_SOURCE "${DIPLOMACY_EMBEDDED_BRIDGE_SOURCE}")
endif()

set(DIPLOMACY_DLL_SOURCES
    src/capture_hook_planner.cpp
    src/embedded_bridge.cpp
    ${DIPLOMACY_EMBEDDED_BRIDGE_PAYLOAD_SOURCE}
    src/feature_definition.cpp
    src/feature_param_state.cpp
    src/ipc_server.cpp
    src/json_util.cpp
    src/hook_manager.cpp
    src/hotkey_state.cpp
    src/logger.cpp
    src/module_resolver.cpp
    src/overlay_controller.cpp
    src/pattern_resolver.cpp
    src/resource_state.cpp
    src/sponsor_activation.cpp
    src/ukl2_verifier.cpp
    src/runtime_controller.cpp
    src/stub_builder.cpp
)

add_library(DiplomacyTrainerDll SHARED
    src/dllmain.cpp
    ${DIPLOMACY_DLL_SOURCES}
)

target_include_directories(DiplomacyTrainerDll PUBLIC include)
target_compile_definitions(DiplomacyTrainerDll PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(DiplomacyTrainerDll PRIVATE user32 gdi32 bcrypt crypt32 iphlpapi)
if(MINGW)
    target_link_options(DiplomacyTrainerDll PRIVATE -static -static-libgcc -static-libstdc++)
endif()
set_target_properties(DiplomacyTrainerDll PROPERTIES OUTPUT_NAME DiplomacyTrainer)

add_executable(DiplomacyTrainerRuntimeSmoke
    tests/runtime_smoke.cpp
    ${DIPLOMACY_DLL_SOURCES}
)

target_include_directories(DiplomacyTrainerRuntimeSmoke PRIVATE include)
target_compile_definitions(DiplomacyTrainerRuntimeSmoke PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(DiplomacyTrainerRuntimeSmoke PRIVATE user32 gdi32 bcrypt crypt32 iphlpapi)

add_test(NAME diplomacy_runtime_smoke COMMAND DiplomacyTrainerRuntimeSmoke)

add_executable(DiplomacyTrainerDllLoadSmoke
    tests/dll_load_smoke.cpp
)

target_include_directories(DiplomacyTrainerDllLoadSmoke PRIVATE include)
target_compile_definitions(DiplomacyTrainerDllLoadSmoke PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

add_test(NAME diplomacy_dll_load_smoke COMMAND DiplomacyTrainerDllLoadSmoke "$<TARGET_FILE:DiplomacyTrainerDll>")

add_executable(DiplomacyTrainerResolverTests
    tests/resolver_tests.cpp
    src/module_resolver.cpp
    src/pattern_resolver.cpp
)

target_include_directories(DiplomacyTrainerResolverTests PRIVATE include)
target_compile_definitions(DiplomacyTrainerResolverTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

add_test(NAME diplomacy_resolver_tests COMMAND DiplomacyTrainerResolverTests)

add_executable(DiplomacyTrainerHookTests
    tests/hook_tests.cpp
    src/capture_hook_planner.cpp
    src/hook_manager.cpp
    src/stub_builder.cpp
)

target_include_directories(DiplomacyTrainerHookTests PRIVATE include)
target_compile_definitions(DiplomacyTrainerHookTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

add_test(NAME diplomacy_hook_tests COMMAND DiplomacyTrainerHookTests)

add_executable(DiplomacyTrainerResourceStateTests
    tests/resource_state_tests.cpp
    src/embedded_bridge.cpp
    ${DIPLOMACY_EMBEDDED_BRIDGE_PAYLOAD_SOURCE}
    src/resource_state.cpp
)

target_include_directories(DiplomacyTrainerResourceStateTests PRIVATE include)
target_compile_definitions(DiplomacyTrainerResourceStateTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

add_test(NAME diplomacy_resource_state_tests COMMAND DiplomacyTrainerResourceStateTests)

add_executable(DiplomacyTrainerFeatureParamTests
    tests/feature_param_tests.cpp
    src/feature_param_state.cpp
    src/json_util.cpp
)

target_include_directories(DiplomacyTrainerFeatureParamTests PRIVATE include)
target_compile_definitions(DiplomacyTrainerFeatureParamTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

add_test(NAME diplomacy_feature_param_tests COMMAND DiplomacyTrainerFeatureParamTests)

add_executable(DiplomacyTrainerHotkeyTests
    tests/hotkey_state_tests.cpp
    src/hotkey_state.cpp
    src/json_util.cpp
)

target_include_directories(DiplomacyTrainerHotkeyTests PRIVATE include)
target_compile_definitions(DiplomacyTrainerHotkeyTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

add_test(NAME diplomacy_hotkey_tests COMMAND DiplomacyTrainerHotkeyTests)

add_executable(DiplomacyTrainerSponsorProductPolicyTests
    tests/sponsor_product_policy_tests.cpp
    src/sponsor_activation.cpp
    src/ukl2_verifier.cpp
    src/json_util.cpp
)

target_include_directories(DiplomacyTrainerSponsorProductPolicyTests PRIVATE include)
target_compile_definitions(DiplomacyTrainerSponsorProductPolicyTests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(DiplomacyTrainerSponsorProductPolicyTests PRIVATE user32 bcrypt crypt32 iphlpapi)

add_test(NAME diplomacy_sponsor_product_policy_tests COMMAND DiplomacyTrainerSponsorProductPolicyTests)
