# Daten und Rechenlogik, bewusst ohne Abhängigkeit zur Oberfläche.
qt_add_library(core STATIC
    BackupStore.h BackupStore.cpp
    Database.h Database.cpp
    Format.h Format.cpp
    Numbering.h Numbering.cpp
    HouseRepository.h HouseRepository.cpp
    ApartmentRepository.h ApartmentRepository.cpp
    TenancyRepository.h TenancyRepository.cpp
    LandlordRepository.h LandlordRepository.cpp
    Statement.h
    StatementRepository.h StatementRepository.cpp
    Billing.h Billing.cpp
    DeviationRepository.h DeviationRepository.cpp
    Income.h Income.cpp
    Water.h Water.cpp
    WaterRepository.h WaterRepository.cpp
)
target_include_directories(core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(core PUBLIC Qt6::Core Qt6::Sql)
