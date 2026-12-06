add_executable(runtime_tests unit/RuntimeTests.cpp)
target_link_libraries(runtime_tests PRIVATE shiplua)

add_test(NAME runtime_tests COMMAND runtime_tests)

foreach(mode RANGE 0 3)
    add_library(native_fixture_${mode} MODULE native/Fixture.c)
    target_include_directories(native_fixture_${mode} PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
    target_compile_definitions(native_fixture_${mode} PRIVATE FIXTURE_MODE=${mode})
endforeach()
add_library(native_missing_export MODULE native/MissingExport.c)
target_include_directories(native_missing_export PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
add_library(native_throw MODULE native/ThrowFixture.cpp)
target_include_directories(native_throw PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
add_library(native_core_fixture MODULE native/CoreFixture.c)
target_include_directories(native_core_fixture PRIVATE "${SHIPLUA_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/native")
add_library(native_core_consumer MODULE native/CoreConsumerFixture.c)
target_include_directories(native_core_consumer PRIVATE "${SHIPLUA_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/native")
add_library(native_hook_core MODULE native/HookCoreFixture.c)
target_include_directories(native_hook_core PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
add_library(native_hook_consumer MODULE native/HookConsumerFixture.c)
target_include_directories(native_hook_consumer PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
add_library(native_escape_fixture MODULE native/EscapeFixture.c)
target_include_directories(native_escape_fixture PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
add_library(native_public_fixture MODULE native/PublicFixture.c)
target_include_directories(native_public_fixture PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
add_executable(native_hook_tests native/NativeHookTests.cpp)
target_link_libraries(native_hook_tests PRIVATE shiplua)
add_test(NAME native_hook_tests COMMAND native_hook_tests)
add_executable(native_provider_tests native/NativeProviderTests.cpp)
target_link_libraries(native_provider_tests PRIVATE shiplua miniz)
add_dependencies(native_provider_tests native_fixture_0 native_fixture_1 native_fixture_2 native_fixture_3 native_missing_export native_throw native_core_fixture native_core_consumer native_hook_core native_hook_consumer native_escape_fixture native_public_fixture)
add_test(NAME native_provider_tests COMMAND native_provider_tests
    $<TARGET_FILE:native_fixture_0> $<TARGET_FILE:native_fixture_1>
    $<TARGET_FILE:native_fixture_2> $<TARGET_FILE:native_fixture_3> $<TARGET_FILE:native_missing_export>
    $<TARGET_FILE:native_throw> $<TARGET_FILE:native_core_fixture>
    $<TARGET_FILE:native_core_consumer> $<TARGET_FILE:native_hook_core>
    $<TARGET_FILE:native_hook_consumer> $<TARGET_FILE:native_escape_fixture>
    $<TARGET_FILE:native_public_fixture>)

# SDK v1 (D13): acesso interno (internal_access + host_layout_id) e pin por função (patch_pins).
add_library(native_internal_fixture MODULE native/InternalFixture.c)
target_include_directories(native_internal_fixture PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
add_executable(native_internal_access_tests native/NativeInternalAccessTests.cpp)
target_link_libraries(native_internal_access_tests PRIVATE shiplua)
add_dependencies(native_internal_access_tests native_internal_fixture)
add_test(NAME native_internal_access_tests COMMAND native_internal_access_tests
    $<TARGET_FILE:native_internal_fixture>)

add_executable(native_sdk_host native/NativeSdkHost.cpp)
target_link_libraries(native_sdk_host PRIVATE shiplua)
add_test(NAME native_independent_mod COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/native/test_independent_mod.py"
    --host $<TARGET_FILE:native_sdk_host> --sdk "${SHIPLUA_SOURCE_DIR}"
    --cmake "${CMAKE_COMMAND}" --generator "${CMAKE_GENERATOR}"
    --platform "${CMAKE_GENERATOR_PLATFORM}")

add_executable(handle_registry_tests unit/HandleRegistryTests.cpp)
target_link_libraries(handle_registry_tests PRIVATE shiplua)

add_test(NAME handle_registry_tests COMMAND handle_registry_tests)

add_executable(mock_actor_provider_tests unit/MockActorProviderTests.cpp)
target_link_libraries(mock_actor_provider_tests PRIVATE shiplua)

add_test(NAME mock_actor_provider_tests COMMAND mock_actor_provider_tests)

add_executable(mod_lifecycle_tests unit/ModLifecycleTests.cpp)
target_link_libraries(mod_lifecycle_tests PRIVATE shiplua)

add_test(NAME mod_lifecycle_tests COMMAND mod_lifecycle_tests)

add_executable(manifest_host_tests unit/ManifestHostTests.cpp)
target_link_libraries(manifest_host_tests PRIVATE shiplua)

add_test(NAME manifest_host_tests COMMAND manifest_host_tests)

# SDK v1 (D13, D15, D17): regras novas do parser.
add_executable(manifest_sdk_v1_tests unit/ManifestSdkV1Tests.cpp)
target_link_libraries(manifest_sdk_v1_tests PRIVATE shiplua)
add_test(NAME manifest_sdk_v1_tests COMMAND manifest_sdk_v1_tests)

add_executable(manifest_discovery_tests unit/ManifestDiscoveryTests.cpp)
target_link_libraries(manifest_discovery_tests PRIVATE shiplua miniz)
target_compile_definitions(manifest_discovery_tests PRIVATE
    SHIPLUA_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

add_test(NAME manifest_discovery_tests COMMAND manifest_discovery_tests)

add_executable(package_extractor_tests unit/PackageExtractorTests.cpp)
target_link_libraries(package_extractor_tests PRIVATE shiplua miniz)

add_test(NAME package_extractor_tests COMMAND package_extractor_tests)

add_executable(semver_tests unit/SemVersionTests.cpp)
target_link_libraries(semver_tests PRIVATE shiplua)

add_test(NAME semver_tests COMMAND semver_tests)

add_executable(dependency_resolver_tests unit/DependencyResolverTests.cpp)
target_link_libraries(dependency_resolver_tests PRIVATE shiplua)

add_test(NAME dependency_resolver_tests COMMAND dependency_resolver_tests)

add_executable(mod_root_loader_tests unit/ModRootLoaderTests.cpp)
target_link_libraries(mod_root_loader_tests PRIVATE shiplua miniz)

add_test(NAME mod_root_loader_tests COMMAND mod_root_loader_tests)

add_executable(event_dispatcher_tests unit/EventDispatcherTests.cpp)
target_link_libraries(event_dispatcher_tests PRIVATE shiplua)

add_test(NAME event_dispatcher_tests COMMAND event_dispatcher_tests)

add_executable(capability_registry_tests unit/CapabilityRegistryTests.cpp)
target_link_libraries(capability_registry_tests PRIVATE shiplua)

add_test(NAME capability_registry_tests COMMAND capability_registry_tests)

add_executable(frame_timer_scheduler_tests unit/FrameTimerSchedulerTests.cpp)
target_link_libraries(frame_timer_scheduler_tests PRIVATE shiplua)

add_test(NAME frame_timer_scheduler_tests COMMAND frame_timer_scheduler_tests)

add_executable(world_session_tests unit/WorldSessionTests.cpp)
target_link_libraries(world_session_tests PRIVATE shiplua)

add_test(NAME world_session_tests COMMAND world_session_tests)

add_executable(portable_item_catalog_tests unit/PortableItemCatalogTests.cpp)
target_link_libraries(portable_item_catalog_tests PRIVATE shiplua)

add_test(NAME portable_item_catalog_tests COMMAND portable_item_catalog_tests)

add_executable(attribute_file_tests unit/AttributeFileTests.cpp)
target_link_libraries(attribute_file_tests PRIVATE shiplua)
add_test(NAME attribute_file_tests COMMAND attribute_file_tests)

add_executable(attribute_registry_tests unit/AttributeRegistryTests.cpp)
target_link_libraries(attribute_registry_tests PRIVATE shiplua)
add_test(NAME attribute_registry_tests COMMAND attribute_registry_tests)

add_executable(attribute_host_tests unit/AttributeHostTests.cpp)
target_link_libraries(attribute_host_tests PRIVATE shiplua)
add_test(NAME attribute_host_tests COMMAND attribute_host_tests)

add_executable(attribute_lua_tests unit/AttributeLuaTests.cpp)
target_link_libraries(attribute_lua_tests PRIVATE shiplua)
add_test(NAME attribute_lua_tests COMMAND attribute_lua_tests)

add_library(native_attributes_fixture MODULE native/AttributesFixture.c)
target_include_directories(native_attributes_fixture PRIVATE "${SHIPLUA_SOURCE_DIR}/include")
set_target_properties(native_attributes_fixture PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)

add_executable(attribute_native_tests native/AttributeNativeTests.cpp)
target_link_libraries(attribute_native_tests PRIVATE shiplua)
add_dependencies(attribute_native_tests native_attributes_fixture)
add_test(NAME attribute_native_tests COMMAND attribute_native_tests $<TARGET_FILE:native_attributes_fixture>)

add_executable(atomic_file_tests unit/AtomicFileTests.cpp)
target_link_libraries(atomic_file_tests PRIVATE shiplua)

add_test(NAME atomic_file_tests COMMAND atomic_file_tests)

add_executable(world_handoff_tests unit/WorldHandoffTests.cpp)
target_link_libraries(world_handoff_tests PRIVATE shiplua)

add_test(NAME world_handoff_tests COMMAND world_handoff_tests)

add_executable(world_asset_catalog_tests unit/WorldAssetCatalogTests.cpp)
target_link_libraries(world_asset_catalog_tests PRIVATE shiplua)

add_test(NAME world_asset_catalog_tests COMMAND world_asset_catalog_tests)

add_executable(generated_api_bindings_tests unit/GeneratedApiBindingsTests.cpp)
target_link_libraries(generated_api_bindings_tests PRIVATE shiplua)

add_test(NAME generated_api_bindings_tests COMMAND generated_api_bindings_tests)

add_executable(lua_api_binding_tests unit/LuaApiBindingTests.cpp)
target_link_libraries(lua_api_binding_tests PRIVATE shiplua)

add_test(NAME lua_api_binding_tests COMMAND lua_api_binding_tests)

add_executable(menu_api_tests unit/MenuApiTests.cpp)
target_link_libraries(menu_api_tests PRIVATE shiplua)

add_test(NAME menu_api_tests COMMAND menu_api_tests)

add_executable(mod_save_store_tests unit/ModSaveStoreTests.cpp)
target_link_libraries(mod_save_store_tests PRIVATE shiplua)
add_test(NAME ModSaveStore COMMAND mod_save_store_tests)

add_executable(lua_actor_observe_tests unit/LuaActorObserveTests.cpp)
target_link_libraries(lua_actor_observe_tests PRIVATE shiplua)
add_test(NAME LuaActorObserve COMMAND lua_actor_observe_tests)

add_executable(key_value_storage_tests unit/KeyValueStorageTests.cpp)
target_link_libraries(key_value_storage_tests PRIVATE shiplua)

add_test(NAME key_value_storage_tests COMMAND key_value_storage_tests)

add_executable(mock_runtime_unit_tests unit/MockRuntimeTests.cpp)
target_link_libraries(mock_runtime_unit_tests PRIVATE shiplua)

add_test(NAME mock_runtime_unit_tests COMMAND mock_runtime_unit_tests)

add_executable(mod_test_runner_tests unit/ModTestRunnerTests.cpp)
target_link_libraries(mod_test_runner_tests PRIVATE shiplua)
target_compile_definitions(mod_test_runner_tests PRIVATE
    SHIPLUA_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

add_test(NAME mod_test_runner_tests COMMAND mod_test_runner_tests)

add_executable(hello_world_conformance_tests conformance/HelloWorldConformanceTests.cpp)
target_link_libraries(hello_world_conformance_tests PRIVATE shiplua)
target_compile_definitions(hello_world_conformance_tests PRIVATE
    SHIPLUA_HELLO_WORLD_PACKAGE="${SHIPLUA_HELLO_WORLD_PACKAGE}")
add_dependencies(hello_world_conformance_tests package_examples)

add_test(NAME hello_world_conformance_tests COMMAND hello_world_conformance_tests)
add_test(NAME hello_world_package_validation
    COMMAND shiplua_manifest_validator "${SHIPLUA_HELLO_WORLD_PACKAGE}")
add_test(NAME hello_world_packaging_tests
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/conformance/test_package_hello_world.py")

# As fixtures antigas declaram api < 1.0: --host-api simula o host da época, para testar só a estrutura.
add_test(NAME validator_valid_file
    COMMAND shiplua_manifest_validator --host-api 0.1.0
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/manifest/valid-minimal.toml")
add_test(NAME validator_valid_directory
    COMMAND shiplua_manifest_validator --host-api 0.5.0
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/validator/valid-mod")

# SDK v1 D42: o validador confere a faixa api contra a API do host (padrão: kApiVersion deste build).
add_test(NAME validator_api_range_host_default
    COMMAND shiplua_manifest_validator "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/hello-world")
set_tests_properties(validator_api_range_host_default PROPERTIES
    PASS_REGULAR_EXPRESSION "Valid: [^\n]*id=" FAIL_REGULAR_EXPRESSION "Invalid:")
add_test(NAME validator_api_range_host_1_0_0
    COMMAND shiplua_manifest_validator --host-api 1.0.0
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/hello-world")
set_tests_properties(validator_api_range_host_1_0_0 PROPERTIES
    PASS_REGULAR_EXPRESSION "Valid: [^\n]*id=" FAIL_REGULAR_EXPRESSION "Invalid:")
add_test(NAME validator_api_range_host_0_5_0
    COMMAND shiplua_manifest_validator --host-api 0.5.0
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/hello-world")
set_tests_properties(validator_api_range_host_0_5_0 PROPERTIES
    PASS_REGULAR_EXPRESSION "Invalid: [^\n]*mod API range '>=1\\.0\\.0 <2\\.0\\.0' does not include host API 0\\.5\\.0"
    FAIL_REGULAR_EXPRESSION "Valid: ")
add_test(NAME validator_api_range_old_mod_current_host
    COMMAND shiplua_manifest_validator
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/manifest/engine-legacy-default.toml")
set_tests_properties(validator_api_range_old_mod_current_host PROPERTIES
    PASS_REGULAR_EXPRESSION "Invalid: [^\n]*mod API range '>=0\\.5\\.0 <0\\.6\\.0' does not include host API 1\\.0\\.0"
    FAIL_REGULAR_EXPRESSION "Valid: ")
add_test(NAME validator_invalid_manifest
    COMMAND shiplua_manifest_validator
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/manifest/invalid-version.toml")
set_tests_properties(validator_invalid_manifest PROPERTIES WILL_FAIL TRUE)
add_test(NAME validator_usage COMMAND shiplua_manifest_validator)
set_tests_properties(validator_usage PROPERTIES WILL_FAIL TRUE)

# SDK v1 D1: chave engine. As linhas "Valid:"/"Invalid:" só saem no caminho certo.
set(SHIPLUA_ENGINE_CASES
    "legacy-default|Valid: [^\n]*engine=extended[^\n]*\nWarning: [^\n]*no 'engine' key"
    "v1-default|Valid: [^\n]*engine=upstream"
    "upstream|Valid: [^\n]*engine=upstream"
    "extended|Valid: [^\n]*engine=extended"
    "invalid|Invalid: [^\n]*invalid field 'engine': must be \"upstream\" or \"extended\"")
foreach(engine_case IN LISTS SHIPLUA_ENGINE_CASES)
    string(FIND "${engine_case}" "|" engine_sep)
    string(SUBSTRING "${engine_case}" 0 ${engine_sep} engine_name)
    math(EXPR engine_sep "${engine_sep} + 1")
    string(SUBSTRING "${engine_case}" ${engine_sep} -1 engine_regex)
    # As fixtures v1 pedem >=1.0; as legadas pedem 0.5.x e só cabem num host 0.5.0.
    set(engine_host_api 1.0.0)
    if(engine_name MATCHES "^(legacy-default|upstream|invalid)$")
        set(engine_host_api 0.5.0)
    endif()
    add_test(NAME validator_engine_${engine_name}
        COMMAND shiplua_manifest_validator --host-api ${engine_host_api}
            "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/manifest/engine-${engine_name}.toml")
    set_tests_properties(validator_engine_${engine_name} PROPERTIES
        PASS_REGULAR_EXPRESSION "${engine_regex}")
endforeach()
set_tests_properties(validator_engine_v1-default validator_engine_upstream validator_engine_extended
    PROPERTIES FAIL_REGULAR_EXPRESSION "Warning:|Invalid:")

foreach(parent IN ITEMS existing missing)
    add_test(NAME validator_missing_file_${parent}_parent
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_manifest_validator_missing_path.py"
            --validator "$<TARGET_FILE:shiplua_manifest_validator>"
            --parent "${parent}")
endforeach()

add_test(NAME api_schema_validation
    COMMAND "${Python3_EXECUTABLE}" "${SHIPLUA_SOURCE_DIR}/tools/validate_api_schemas.py")
add_test(NAME api_schema_validation_tests
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/schema/test_validate_api_schemas.py")
add_test(NAME api_cpp_codegen_check
    COMMAND "${Python3_EXECUTABLE}" "${SHIPLUA_SOURCE_DIR}/tools/generate_cpp_api.py" --check)
add_test(NAME api_cpp_codegen_tests
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/schema/test_generate_cpp_api.py")
add_test(NAME api_docs_codegen_check
    COMMAND "${Python3_EXECUTABLE}" "${SHIPLUA_SOURCE_DIR}/tools/generate_api_docs.py" --check)
add_test(NAME api_docs_codegen_tests
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/schema/test_generate_api_docs.py")

find_program(SHIPLUA_POWERSHELL_EXECUTABLE NAMES pwsh powershell)
if(SHIPLUA_POWERSHELL_EXECUTABLE)
    add_test(NAME build_game_script_tests
        COMMAND "${SHIPLUA_POWERSHELL_EXECUTABLE}"
                -NoProfile
                -ExecutionPolicy Bypass
                -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/BuildGameScriptTests.ps1"
                -ScriptPath "${SHIPLUA_SOURCE_DIR}/build-game.ps1")
    add_test(NAME build_linkspan_packaging_tests
        COMMAND "${SHIPLUA_POWERSHELL_EXECUTABLE}"
                -NoProfile
                -ExecutionPolicy Bypass
                -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/BuildLinkSpanPackagingTests.ps1"
                -ModulePath "${SHIPLUA_SOURCE_DIR}/tools/LinkSpanPackaging.psm1")
endif()

add_executable(api_contract_tests contract/ApiContractTests.cpp)
target_link_libraries(api_contract_tests PRIVATE shiplua)
target_compile_definitions(api_contract_tests PRIVATE
    SHIPLUA_GENERATED_DIR="${SHIPLUA_SOURCE_DIR}/generated")

add_test(NAME api_contract_tests COMMAND api_contract_tests)

add_executable(mock_runtime_tests contract/MockRuntimeTests.cpp)
target_link_libraries(mock_runtime_tests PRIVATE shiplua lua_static)
target_compile_definitions(mock_runtime_tests PRIVATE
    SHIPLUA_GENERATED_DIR="${SHIPLUA_SOURCE_DIR}/generated")

add_test(NAME mock_runtime_tests COMMAND mock_runtime_tests)

add_test(NAME api_contract_codegen_check
    COMMAND "${Python3_EXECUTABLE}" "${SHIPLUA_SOURCE_DIR}/tools/generate_api_contracts.py" --check)
add_test(NAME api_contract_codegen_tests
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/schema/test_generate_api_contracts.py")

# ---------------------------------------------------------------------------
# MODSDK-004 — mod test runner (mock runtime) via CLI
# ---------------------------------------------------------------------------
add_test(NAME mod_runner_example
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/frame-counter")
add_test(NAME mod_runner_example_mm
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/frame-counter" --game mm)
add_test(NAME actor_spawn_example_oot
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/actor-spawn" --game oot)
add_test(NAME actor_spawn_example_mm
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/actor-spawn" --game mm)
add_test(NAME mod_runner_fixture_passing
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mod-runner/passing-mod")
add_test(NAME mod_runner_fixture_failing
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mod-runner/failing-mod")
set_tests_properties(mod_runner_fixture_failing PROPERTIES WILL_FAIL TRUE)
add_test(NAME mod_runner_fixture_no_tests
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mod-runner/no-tests-mod")
add_test(NAME mod_runner_package
    COMMAND shiplua_mod_test_runner "${SHIPLUA_HELLO_WORLD_PACKAGE}")
add_test(NAME mod_runner_usage COMMAND shiplua_mod_test_runner)
set_tests_properties(mod_runner_usage PROPERTIES WILL_FAIL TRUE)

add_test(NAME shipmod_cli_tests
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_shipmod.py")
add_test(NAME zip_package_tools
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_zip_packages.py"
        --validator $<TARGET_FILE:shiplua_manifest_validator>
        --runner $<TARGET_FILE:shiplua_mod_test_runner>
        --sdk "${SHIPLUA_SOURCE_DIR}")
add_test(NAME hello_runtime_manifest_validation
    COMMAND shiplua_manifest_validator "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/hello-runtime")
add_test(NAME hello_runtime_mod_tests_oot
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/hello-runtime" --game oot)
add_test(NAME hello_runtime_mod_tests_mm
    COMMAND shiplua_mod_test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mods/hello-runtime" --game mm)
