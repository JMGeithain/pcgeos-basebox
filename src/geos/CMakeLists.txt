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

# tlse.c embeds libtomcrypt.h; both are vendored third-party code whose
# warnings would otherwise fail the zero-warning Windows CI (this was
# already the case on main before the floppy chooser). Silence warnings
# for that translation unit only, not for the GEOS host code itself.
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
  set_source_files_properties(tlse.c PROPERTIES
                              COMPILE_OPTIONS "-Wno-everything")
endif()
