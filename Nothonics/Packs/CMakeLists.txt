# Asset packs: things, sounds and pictures for games of one kind, each a library of its own. A game names those that it wants:
#   nt_add_game(... PACKS Basics Medieval)
# Packs are made of small pieces that do not know each other, and the linker leaves out what a game does not use.
set(NT_PACKS Basics Models Medieval Nature Vehicles Pixels Seafaring Places)

foreach(pack IN LISTS NT_PACKS)
    add_subdirectory(${pack})
endforeach()
