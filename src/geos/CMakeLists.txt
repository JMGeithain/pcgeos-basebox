target_sources(libdosboxcommon PRIVATE
  geoshost.cpp
  geoshost_fs.cpp
  geoshost_mem.cpp
  geoshost_hostfs.cpp
  hostfs_lfn.cpp
  hostfs_volume.cpp
  tlse.c
  SDL3_net/SDL_net.c
)

# tlse.c embeds libtomcrypt.h and SDL3_net is vendored as well; these are
# third-party code whose
# warnings would otherwise fail the zero-warning Windows CI (this was
# already the case on main before the floppy chooser). Silence warnings
# for that translation unit only, not for the GEOS host code itself.
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
  # TARGET_DIRECTORY is needed because libdosboxcommon is defined in
  # the top-level CMakeLists.txt; a plain source property set here in
  # src/geos would not apply to that target.
  set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/tlse.c"
                              "${CMAKE_CURRENT_SOURCE_DIR}/SDL3_net/SDL_net.c"
                              TARGET_DIRECTORY libdosboxcommon
                              PROPERTIES COMPILE_OPTIONS "-Wno-everything")
endif()
