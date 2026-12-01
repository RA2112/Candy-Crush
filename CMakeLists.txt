cmake_minimum_required(VERSION 3.28)
project(CandyCrush LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(BUILD_SHARED_LIBS OFF)   # link SFML statically, so no DLLs to copy

include(FetchContent)
FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.0.2
    GIT_SHALLOW ON
    SYSTEM)
FetchContent_MakeAvailable(SFML)

add_executable(CandyCrush src/main.cpp)
target_link_libraries(CandyCrush PRIVATE SFML::Graphics SFML::Audio)
target_compile_definitions(CandyCrush PRIVATE
    CANDY_CRUSH_PROJECT_DIR="${CMAKE_SOURCE_DIR}")

# Keep the level file beside the executable in the build directory.
configure_file(level.txt level.txt COPYONLY)

# Copy the optional audio assets beside the executable.
configure_file(assets/audio/invalid_swap_1.wav
               assets/audio/invalid_swap_1.wav COPYONLY)
configure_file(assets/audio/invalid_swap_2.wav
               assets/audio/invalid_swap_2.wav COPYONLY)
configure_file(assets/audio/match_rizz.mp3
               assets/audio/match_rizz.mp3 COPYONLY)
configure_file(assets/audio/combo_sheesh.mp3
               assets/audio/combo_sheesh.mp3 COPYONLY)
configure_file(assets/audio/victory_lets_go.mp3
               assets/audio/victory_lets_go.mp3 COPYONLY)
configure_file(assets/audio/record_gigachad.mp3
               assets/audio/record_gigachad.mp3 COPYONLY)
configure_file(assets/audio/game_over_fine.mp3
               assets/audio/game_over_fine.mp3 COPYONLY)
# Copy the six selected candy sprites beside the executable.  The game only
# loads from assets/candies at runtime; the references folder is not needed.
configure_file(assets/candies/red.png assets/candies/red.png COPYONLY)
configure_file(assets/candies/orange.png assets/candies/orange.png COPYONLY)
configure_file(assets/candies/yellow.png assets/candies/yellow.png COPYONLY)
configure_file(assets/candies/green.png assets/candies/green.png COPYONLY)
configure_file(assets/candies/blue.png assets/candies/blue.png COPYONLY)
configure_file(assets/candies/purple.png assets/candies/purple.png COPYONLY)
