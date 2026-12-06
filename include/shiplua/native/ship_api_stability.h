#ifndef SHIP_API_STABILITY_H
#define SHIP_API_STABILITY_H

/* SDK v1 (D3/D6/D7): stability levels of the Link-Span SDK.
 *
 * STABLE        No break outside a major version. Removal needs a stable
 *               replacement first and a deprecation window of at least 2 SDK
 *               minors AND 90 days, whichever is longer (D7). Nothing stable
 *               hands out a raw pointer to a game struct, not even an opaque
 *               one (D3), and nothing stable depends on the layout id (D4).
 * EXPERIMENTAL  Supported and tested, but may change in a minor version with a
 *               changelog note. A native mod that converts a game pointer or
 *               uses the public symbol catalog declares host_layout_id (D15).
 * INTERNAL      No guarantee; may change in any build. Only for the host and
 *               core extensions (soh.symbols, install_patch/remove_patch, the
 *               internal catalog, internal_access, patch pins, the deprecated
 *               host_fingerprints).
 *
 * Anything a header does not mark is INTERNAL. The per-item list of the OoT
 * host is oot_api_levels.h; the documentation is docs/sdk-api-levels.md. */
#define LINKSPAN_API_STABLE 1
#define LINKSPAN_API_EXPERIMENTAL 2
#define LINKSPAN_API_INTERNAL 3

/* Deprecation marker (D7). Use it on a declaration that has a stable
 * replacement; the text names the replacement and the removal version, e.g.
 * LINKSPAN_API_DEPRECATED("use foo_v2; removal in sdk-v2.0.0"). The host also
 * logs one warning per mod and session when the deprecated item is used. */
#if defined(__cplusplus) && __cplusplus >= 201402L
#define LINKSPAN_API_DEPRECATED(message) [[deprecated(message)]]
#elif defined(_MSC_VER)
#define LINKSPAN_API_DEPRECATED(message) __declspec(deprecated(message))
#elif defined(__GNUC__) || defined(__clang__)
#define LINKSPAN_API_DEPRECATED(message) __attribute__((deprecated(message)))
#else
#define LINKSPAN_API_DEPRECATED(message)
#endif

/* Levels of the ShipNativeRuntime members (ship_native_abi.h). */
#define SHIP_NATIVE_RUNTIME_REGISTER_FUNCTION_STABILITY LINKSPAN_API_STABLE
#define SHIP_NATIVE_RUNTIME_GET_SERVICE_STABILITY LINKSPAN_API_STABLE
#define SHIP_NATIVE_RUNTIME_REGISTER_SERVICE_STABILITY LINKSPAN_API_STABLE
#define SHIP_NATIVE_RUNTIME_REGISTER_HOOK_STABILITY LINKSPAN_API_STABLE
#define SHIP_NATIVE_RUNTIME_UNREGISTER_HOOK_STABILITY LINKSPAN_API_STABLE
#define SHIP_NATIVE_RUNTIME_DECLARE_HOOK_POINT_STABILITY LINKSPAN_API_EXPERIMENTAL
#define SHIP_NATIVE_RUNTIME_DISPATCH_HOOK_STABILITY LINKSPAN_API_EXPERIMENTAL
#define SHIP_NATIVE_RUNTIME_GET_HOST_FINGERPRINT_STABILITY LINKSPAN_API_EXPERIMENTAL
/* Public catalog path (ABI 1.4) is EXPERIMENTAL; private soh.symbols names
 * through the same function are INTERNAL. */
#define SHIP_NATIVE_RUNTIME_RESOLVE_SYMBOL_STABILITY LINKSPAN_API_EXPERIMENTAL
#define SHIP_NATIVE_RUNTIME_INSTALL_PATCH_STABILITY LINKSPAN_API_INTERNAL
#define SHIP_NATIVE_RUNTIME_REMOVE_PATCH_STABILITY LINKSPAN_API_INTERNAL

#endif
