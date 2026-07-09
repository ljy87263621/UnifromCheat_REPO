cmake_minimum_required(VERSION 3.24)

project(DiplomacyInjectedTrainer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

add_subdirectory(native/DiplomacyTrainerDll)
add_subdirectory(native/DiplomacyTrainerInjector)
