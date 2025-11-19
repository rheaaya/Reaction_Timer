# Reaction Timer application
add_executable(reaction_timer
    src/reaction_timer.c
)

target_link_libraries(reaction_timer hal)
target_include_directories(reaction_timer PRIVATE include)
