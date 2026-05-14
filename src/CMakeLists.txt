# Pegar apenas os arquivos de código C, ignorando arquivos de sistema ou lixo
FILE(GLOB_RECURSE app_sources ${CMAKE_SOURCE_DIR}/src/*.c)

# Avisar ao compilador onde procurar os arquivos .h
idf_component_register(
    SRCS ${app_sources}
    INCLUDE_DIRS ${CMAKE_SOURCE_DIR}/src
)