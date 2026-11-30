cmake_minimum_required(VERSION 3.16)
project(retroarch-menu VERSION 1.21.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)
find_package(Qt6 REQUIRED COMPONENTS Widgets Network DBus)

add_executable(retroarch-menu
    src/main.cpp
    src/retroarch.cpp src/retroarch.h
    src/janela.cpp src/janela.h
    src/controles.cpp src/controles.h
    src/esquemas.cpp src/esquemas.h
    src/atalho.cpp src/atalho.h
    src/nucleos.cpp src/nucleos.h
    src/pistola.cpp src/pistola.h
    src/netplay.cpp src/netplay.h
    src/traducao.cpp src/traducao.h
)
target_link_libraries(retroarch-menu PRIVATE Qt6::Widgets Qt6::Network Qt6::DBus)
target_compile_definitions(retroarch-menu PRIVATE APP_VERSION="${PROJECT_VERSION}")

# Teste de cliques (QtTest): cmake -DTESTES=ON; rode com HOME de uma cópia da configuração.
option(TESTES "Compilar o teste de cliques" OFF)
if(TESTES)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(teste-cliques tests/teste_cliques.cpp src/retroarch.cpp src/janela.cpp src/janela.h
                   src/controles.cpp src/controles.h src/esquemas.cpp src/esquemas.h src/atalho.cpp src/atalho.h src/nucleos.cpp src/nucleos.h src/pistola.cpp src/pistola.h src/netplay.cpp src/netplay.h src/traducao.cpp src/traducao.h)
    target_include_directories(teste-cliques PRIVATE src)
    target_link_libraries(teste-cliques PRIVATE Qt6::Widgets Qt6::Network Qt6::DBus Qt6::Test)
    target_compile_definitions(teste-cliques PRIVATE APP_VERSION="${PROJECT_VERSION}")
endif()

install(TARGETS retroarch-menu RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES dados/io.github.alexandreafz.retroarchmenu.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
# perfis prontos (teclado por console e controle); o usuário copia para ~/.config/retroarch-menu/
install(DIRECTORY perfis/ DESTINATION ${CMAKE_INSTALL_DATADIR}/retroarch-menu/perfis)
