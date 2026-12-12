#include "precompiled.h"

#include "semantics/utils/document_encryption_settings.h"

namespace vanillapdf {
namespace semantics {

    using namespace syntax;

    DocumentEncryptionSettings::DocumentEncryptionSettings() {
        m_algorithm = EncryptionAlgorithm::RC4;
        m_key_length = 40;
        m_permissions = UserAccessPermissionFlags::None;
    }

    int32_t DocumentEncryptionSettings::GetPermissionInteger(UserAccessPermissionFlags value) {
        // ISO 32000 Table 22: a set bit grants the action, a clear bit denies it.
        // Start from a value that denies every action and set the bit of each
        // flag that the caller passes. The reserved bits 7-8 and 13-32 stay 1.
        int32_t permission_value = -1;

        // Every permission bit of ISO 32000 Table 22.
        // It is not a public flag: a caller grants each action explicitly,
        // and a later revision of the standard can define more bits.
        const int32_t all_permissions =
            UserAccessPermissionFlags::PrintDegraded |
            UserAccessPermissionFlags::ModifyContents |
            UserAccessPermissionFlags::CopyAndExtract |
            UserAccessPermissionFlags::AddAnnotations |
            UserAccessPermissionFlags::FillForms |
            UserAccessPermissionFlags::ExtractText |
            UserAccessPermissionFlags::AssembleDocument |
            UserAccessPermissionFlags::PrintFaithful;

        permission_value &= ~all_permissions;

        // ISO 32000 Table 22: bit positions 1 and 2 are reserved and shall be 0.
        // Leaving them set yields a /P value (e.g. -1) that we can still decrypt
        // ourselves but that standards-compliant readers reject: for the V<=4
        // security handlers /P is folded into the file encryption key, and a
        // conformant reader normalizes these reserved bits before deriving it.
        permission_value &= ~0x1;
        permission_value &= ~0x2;

        if (value & UserAccessPermissionFlags::PrintDegraded) {
            permission_value |= UserAccessPermissionFlags::PrintDegraded;
        }

        if (value & UserAccessPermissionFlags::ModifyContents) {
            permission_value |= UserAccessPermissionFlags::ModifyContents;
        }

        if (value & UserAccessPermissionFlags::CopyAndExtract) {
            permission_value |= UserAccessPermissionFlags::CopyAndExtract;
        }

        if (value & UserAccessPermissionFlags::AddAnnotations) {
            permission_value |= UserAccessPermissionFlags::AddAnnotations;
        }

        if (value & UserAccessPermissionFlags::FillForms) {
            permission_value |= UserAccessPermissionFlags::FillForms;
        }

        if (value & UserAccessPermissionFlags::ExtractText) {
            permission_value |= UserAccessPermissionFlags::ExtractText;
        }

        if (value & UserAccessPermissionFlags::AssembleDocument) {
            permission_value |= UserAccessPermissionFlags::AssembleDocument;
        }

        if (value & UserAccessPermissionFlags::PrintFaithful) {
            permission_value |= UserAccessPermissionFlags::PrintFaithful;
        }

        return permission_value;
    }

    DocumentEncryptionSettings::UserAccessPermissionFlags DocumentEncryptionSettings::GetPermissionFlags(uint32_t value) noexcept {

        // Every permission bit of ISO 32000 Table 22, see GetPermissionInteger
        const uint32_t all_permissions =
            UserAccessPermissionFlags::PrintDegraded |
            UserAccessPermissionFlags::ModifyContents |
            UserAccessPermissionFlags::CopyAndExtract |
            UserAccessPermissionFlags::AddAnnotations |
            UserAccessPermissionFlags::FillForms |
            UserAccessPermissionFlags::ExtractText |
            UserAccessPermissionFlags::AssembleDocument |
            UserAccessPermissionFlags::PrintFaithful;

        uint32_t permission_flags = value & all_permissions;
        return static_cast<UserAccessPermissionFlags>(permission_flags);
    }

} // semantics
} // vanillapdf
