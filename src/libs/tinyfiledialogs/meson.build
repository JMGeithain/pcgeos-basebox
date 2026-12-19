# tinyfiledialogs: native host file dialogs (see LICENSE.txt).
# Used by the floppy image chooser to let the user pick a disk image
# from the host filesystem while the emulator keeps running.
libtinyfiledialogs = static_library(
    'tinyfiledialogs',
    'tinyfiledialogs.c',
    override_options: ['warning_level=0'],
)

libtinyfiledialogs_dep = declare_dependency(
    link_with: libtinyfiledialogs,
    include_directories: '.',
)
