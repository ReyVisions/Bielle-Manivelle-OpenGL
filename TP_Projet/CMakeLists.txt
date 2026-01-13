cmake_minimum_required(VERSION 3.10)
project(TP_Projet)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Trouve les packages nécessaires
find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

# Définition des fichiers sources et headers
file(GLOB SRC_FILES *.cpp)

# Ajoute glad.c avec des options de compilation spécifiques
set(GLAD_SRC "${CMAKE_SOURCE_DIR}/glimac/third-party/glad/src/glad.c")
set_source_files_properties(${GLAD_SRC} PROPERTIES COMPILE_FLAGS "-Wno-pedantic")

# Ajoute glad.c à la liste des sources
list(APPEND SRC_FILES ${GLAD_SRC})

# Ajout de l'exécutable
add_executable(TP_Projet ${SRC_FILES})

# Ajoute les répertoires d'inclusion
target_include_directories(TP_Projet PUBLIC
    "${CMAKE_SOURCE_DIR}/glimac/third-party/glad/include"
    "${CMAKE_SOURCE_DIR}/glimac/third-party/glfw/include"
    "${CMAKE_SOURCE_DIR}/glimac/third-party/glm"
)

# Lier les bibliothèques nécessaires
target_link_libraries(TP_Projet SDL2::SDL2 OpenGL::GL)

# Propriétés de compilation (sans -Wpedantic pour tout le projet)
if (MSVC)
    target_compile_options(TP_Projet PRIVATE /W3)
else()
    target_compile_options(TP_Projet PRIVATE -Wall -Wextra)
endif()
