# tinyfiledialogs: native host file dialogs (see LICENSE.txt).
# Used by the floppy image chooser to let the user pick a disk image
# from the host filesystem while the emulator keeps running.
add_library(libtinyfiledialogs STATIC tinyfiledialogs.c)

if(CMAKE_C_COMPILER_ID MATCHES "Clang")
  # Upstream casts FARPROC to a typed function pointer when looking up
  # RtlGetVersion; harmless here, and the file is embedded unmodified.
  target_compile_options(libtinyfiledialogs
                         PRIVATE "-Wno-cast-function-type-mismatch")
endif()

target_include_directories(libtinyfiledialogs PUBLIC .)

if(WIN32)
  # The Windows implementation calls the common dialog and shell APIs.
  target_link_libraries(libtinyfiledialogs PUBLIC
    comdlg32
    ole32
    user32
    shell32
    gdi32
  )
endif()
