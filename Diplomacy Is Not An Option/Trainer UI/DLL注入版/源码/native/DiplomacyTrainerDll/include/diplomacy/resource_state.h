#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diplomacy/generated/features.hpp"

namespace diplomacy {

enum class ResourceReadError {
    None,
    MissingCapture,
    InvalidAddress,
};

struct ResourceReadResult {
    bool ok = false;
    ResourceReadError error = ResourceReadError::None;
    std::uintptr_t address = 0;
    std::int32_t value = 0;
    const char* source = "unresolved";
    bool retained = true;
};

class ResourceState {
public:
    void UpdateCapture(std::string feature_name, std::string slot_name, std::uintptr_t value);
    void TrackCaptureSlot(std::string feature_name, std::string slot_name, std::uintptr_t slot_address);
    ResourceReadResult Read(const generated::ResourceDefinition& resource) const;
    ResourceReadResult Write(const generated::ResourceDefinition& resource, std::int32_t value) const;
    std::string DebugProbe(std::string_view resource_id, std::int32_t value, bool write) const;
    std::string ManagedFeatureState(std::string_view feature_id) const;
    std::string SetManagedFeature(std::string_view feature_id, bool enabled) const;
    std::string TickManagedFeatures() const;
    std::string ManagedParamState(std::string_view param_id) const;
    std::string SetManagedParam(std::string_view param_id, double value) const;
    std::string CurrentUnitState() const;
    std::string SetCurrentUnitField(std::int32_t field_id, double value) const;
    std::string RestoreManagedFeatures() const;
    void ShutdownManagedBridgeDispatcher() const;
    bool HasFeatureCapture(const std::string& feature_name) const;
    bool HasAnyCapture() const;

private:
    struct CapturedSlot {
        std::uintptr_t value = 0;
        std::uintptr_t slot_address = 0;
    };
    using SlotMap = std::map<std::string, CapturedSlot>;

    ResourceReadResult ResolveAddress(const generated::ResourceDefinition& resource) const;
    ResourceReadResult ResolveCapturedAddress(const generated::ResourceDefinition& resource) const;
    std::uintptr_t LocateResourceState() const;
    std::uintptr_t TryLocateResourceStateViaMono() const;
    bool TryReadResourceStateViaManagedBridge(const generated::ResourceDefinition& resource, ResourceReadResult& result) const;
    bool TryWriteResourceStateViaManagedBridge(const generated::ResourceDefinition& resource, std::int32_t value, ResourceReadResult& result) const;
    bool TryWriteResourceStateViaMono(const generated::ResourceDefinition& resource, std::int32_t value, ResourceReadResult& result) const;
    std::uintptr_t TryLocateResourceStateFromCapturedAddresses(const std::map<std::string, std::int32_t>& known) const;
    std::map<std::string, std::int32_t> ReadAvailableCapturedResourceValues() const;
    bool ReadCapturedResourceValue(std::string_view resource_id, std::int32_t& value) const;
    bool ReadCapturedResourceAddress(std::string_view resource_id, std::uintptr_t& address) const;
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> CapturedResourceRegions() const;
    bool ResourceStateLooksPlausible(std::uintptr_t address) const;
    bool ResourceStateMatches(std::uintptr_t address, const std::map<std::string, std::int32_t>& known) const;

    std::map<std::string, SlotMap> captures_;
    mutable std::uintptr_t resource_state_address_ = 0;
    mutable const char* resource_state_source_ = "none";
    mutable std::string failed_resource_state_scan_signature_;
};

}  // namespace diplomacy
