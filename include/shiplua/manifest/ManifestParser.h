#pragma once

#include <string>

#include "shiplua/manifest/Manifest.h"
#include "shiplua/runtime/Result.h"

namespace ShipLua {

// Parses manifest.toml content into a Manifest.
//
// Never throws. TOML syntax errors and missing required fields
// (id, name, version, api, entrypoint) are reported as
// ErrorCode::InvalidArgument with a human-readable message that includes
// `sourceName` (and line/column for syntax errors). Unknown/extra keys are
// ignored for forward compatibility.
Result<Manifest> ParseManifestString(const std::string& toml,
                                     const std::string& sourceName = "manifest.toml");

// Reads `path` from disk and parses it. Missing/unreadable files are
// reported as ErrorCode::InvalidArgument.
Result<Manifest> ParseManifestFile(const std::string& path);

// SDK v1 D1: engine the host must run for this mod.
// - `engine` declared: that value.
// - not declared and `api` requires >= 1.0: Upstream.
// - not declared and `api` below 1.0 (legacy): Extended, with legacyDefault =
//   true so the host can warn (pre-v1 mods keep today's behavior until rebuilt).
EngineResolution ResolveEngineMode(const Manifest& manifest);

} // namespace ShipLua
