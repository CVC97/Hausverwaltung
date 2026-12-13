# Daten und Rechenlogik, bewusst ohne Abhängigkeit zur Oberfläche.
qt_add_library(core STATIC
    Database.h Database.cpp
    HouseRepository.h HouseRepository.cpp
)
target_include_directories(core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(core PUBLIC Qt6::Core Qt6::Sql)
