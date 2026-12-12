# Version information for Vanilla.PDF

# Set production version
set(VANILLAPDF_VERSION_MAJOR 2)
set(VANILLAPDF_VERSION_MINOR 4)
set(VANILLAPDF_VERSION_PATCH 0)
set(VANILLAPDF_VERSION_BUILD 0)
set(VANILLAPDF_VERSION_BUILD_STRING "")

# Allow CI to override patch version (e.g., 999 for nightly builds)
if(VANILLAPDF_VERSION_PATCH_OVERRIDE)
    set(VANILLAPDF_VERSION_PATCH ${VANILLAPDF_VERSION_PATCH_OVERRIDE})
endif()

# Allow CI to override build version (e.g., 20251228 for nightly builds)
if(VANILLAPDF_VERSION_BUILD_OVERRIDE)
    set(VANILLAPDF_VERSION_BUILD ${VANILLAPDF_VERSION_BUILD_OVERRIDE})
    set(VANILLAPDF_VERSION_BUILD_STRING ".${VANILLAPDF_VERSION_BUILD_OVERRIDE}")
endif()

# VANILLAPDF_VERSION_NUMBER in the generated c_vanillapdf_config.h is
# major * 1000000 + minor * 1000 + patch, so a minor or patch above 999
# would change the next part of the version. A major above 999 is also
# rejected: from 2148 on, the number no longer fits a 32-bit int.
foreach(VERSION_PART IN ITEMS MAJOR MINOR PATCH)
    if(NOT VANILLAPDF_VERSION_${VERSION_PART} MATCHES "^[0-9]+$" OR VANILLAPDF_VERSION_${VERSION_PART} GREATER 999)
        message(FATAL_ERROR "VANILLAPDF_VERSION_${VERSION_PART} must be a number from 0 to 999, got '${VANILLAPDF_VERSION_${VERSION_PART}}'")
    endif()
endforeach()

# Optional build suffix for pre-release builds (without leading separator).
# The separator is added per format: '-' for semver/NuGet, '~' for DEB/RPM.
# Examples: dev, alpha.1, beta.1, rc.1, nightly.main
if(NOT DEFINED VANILLAPDF_VERSION_BUILD_SUFFIX)
    set(VANILLAPDF_VERSION_BUILD_SUFFIX "")
endif()

# Compose full version string for configuration files
# Examples: 2.3.0, 2.3.0-dev, 2.3.0-alpha.1, 2.3.0-rc.1, 2.3.999.20251228-nightly.main
set(VANILLAPDF_VERSION "${VANILLAPDF_VERSION_MAJOR}.${VANILLAPDF_VERSION_MINOR}.${VANILLAPDF_VERSION_PATCH}${VANILLAPDF_VERSION_BUILD_STRING}")
if(VANILLAPDF_VERSION_BUILD_SUFFIX)
    set(VANILLAPDF_VERSION "${VANILLAPDF_VERSION}-${VANILLAPDF_VERSION_BUILD_SUFFIX}")
endif()
