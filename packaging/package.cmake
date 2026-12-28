# What goes into the zip for players. Make it with:
#   cmake --build --preset windows-release
#   cpack --preset windows-release
# and check it with packaging/check_package.ps1.

install(TARGETS nightshift RUNTIME DESTINATION . COMPONENT game)
install(FILES $<TARGET_RUNTIME_DLLS:nightshift> DESTINATION . COMPONENT game)

# The Visual C++ runtime goes beside the program, so that players need not install it.
set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
set(CMAKE_INSTALL_SYSTEM_RUNTIME_COMPONENT game)
include(InstallRequiredSystemLibraries)

# The greybox is a test level.
install(DIRECTORY data shaders DESTINATION . COMPONENT game PATTERN "greybox.json" EXCLUDE)

configure_file(packaging/README.txt.in README.txt @ONLY NEWLINE_STYLE WIN32)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/README.txt DESTINATION . COMPONENT game)
configure_file(LICENSE LICENSE.txt COPYONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt DESTINATION . COMPONENT game)

# The licences of the libraries, which ask to be passed on with the program.
set(licences ${CMAKE_CURRENT_BINARY_DIR}/THIRD_PARTY_LICENCES.txt)
file(WRITE ${licences} "NIGHTSHIFT uses these libraries.\n")
foreach(library glfw3 glad glm imgui nlohmann-json miniaudio)
    file(READ ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/${library}/copyright text)
    file(APPEND ${licences} "\n==== ${library} ====\n\n${text}\n")
endforeach()
install(FILES ${licences} DESTINATION . COMPONENT game)

set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME NIGHTSHIFT)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_FILE_NAME NIGHTSHIFT-${PROJECT_VERSION}-windows)
set(CPACK_PACKAGE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/package)
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_COMPONENTS_ALL game)
set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_GROUPING ALL_COMPONENTS_IN_ONE)
set(CPACK_COMPONENT_INCLUDE_TOPLEVEL_DIRECTORY ON)
include(CPack)
