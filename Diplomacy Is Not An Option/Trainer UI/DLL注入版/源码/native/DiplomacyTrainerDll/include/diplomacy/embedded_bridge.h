#pragma once

#include <cstddef>
#include <string>

namespace diplomacy {

constexpr const char* kManagedBridgeAssemblyName = "DiplomacyTrainerManagedBridgeRuntimeV5";
constexpr const char* kManagedBridgeDllName = "DiplomacyTrainerManagedBridgeRuntimeV5.dll";

const unsigned char* EmbeddedManagedBridgeData();
std::size_t EmbeddedManagedBridgeSize();
const char* EmbeddedManagedBridgeSha256();

std::string EnsureEmbeddedManagedBridgeRuntime();
std::string EmbeddedManagedBridgeStatusJson();

}  // namespace diplomacy
