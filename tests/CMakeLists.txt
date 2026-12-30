qt_add_executable(tst_core tst_core.cpp)
target_link_libraries(tst_core PRIVATE core Qt6::Test)
add_test(NAME core COMMAND tst_core)

qt_add_executable(tst_backup
    tst_backup.cpp
    "${PROJECT_SOURCE_DIR}/src/app/BackupModel.h"
    "${PROJECT_SOURCE_DIR}/src/app/BackupModel.cpp"
    "${PROJECT_SOURCE_DIR}/src/app/ListModel.h"
    "${PROJECT_SOURCE_DIR}/src/app/ListModel.cpp"
)
target_include_directories(tst_backup PRIVATE "${PROJECT_SOURCE_DIR}/src/app")
target_link_libraries(tst_backup PRIVATE core Qt6::Test)
add_test(NAME backup COMMAND tst_backup)

qt_add_executable(tst_navigation
    tst_navigation.cpp
    "${PROJECT_SOURCE_DIR}/src/app/NavigationModel.h"
    "${PROJECT_SOURCE_DIR}/src/app/NavigationModel.cpp"
)
target_include_directories(tst_navigation PRIVATE "${PROJECT_SOURCE_DIR}/src/app")
target_link_libraries(tst_navigation PRIVATE core Qt6::Test)
add_test(NAME navigation COMMAND tst_navigation)

qt_add_executable(tst_letter
    tst_letter.cpp
    "${PROJECT_SOURCE_DIR}/src/app/Letter.h"
    "${PROJECT_SOURCE_DIR}/src/app/Letter.cpp"
    "${PROJECT_SOURCE_DIR}/src/app/IncomeTable.h"
    "${PROJECT_SOURCE_DIR}/src/app/IncomeTable.cpp"
    "${PROJECT_SOURCE_DIR}/src/app/PdfTable.h"
    "${PROJECT_SOURCE_DIR}/src/app/PdfTable.cpp"
    "${PROJECT_SOURCE_DIR}/src/app/WaterTable.h"
    "${PROJECT_SOURCE_DIR}/src/app/WaterTable.cpp"
)
target_include_directories(tst_letter PRIVATE "${PROJECT_SOURCE_DIR}/src/app")
target_link_libraries(tst_letter PRIVATE core qrcodegen Qt6::Gui Qt6::Test)
add_test(NAME letter COMMAND tst_letter)

qt_add_executable(tst_input
    tst_input.cpp
    "${PROJECT_SOURCE_DIR}/src/app/InputRule.h"
    "${PROJECT_SOURCE_DIR}/src/app/InputRule.cpp"
)
target_include_directories(tst_input PRIVATE "${PROJECT_SOURCE_DIR}/src/app")
target_link_libraries(tst_input PRIVATE core Qt6::Quick Qt6::Test)
add_test(NAME input COMMAND tst_input)

qt_add_executable(tst_scroll tst_scroll.cpp)
target_compile_definitions(tst_scroll PRIVATE QML_DIR="${PROJECT_SOURCE_DIR}/src/app/qml")
target_link_libraries(tst_scroll PRIVATE Qt6::Quick Qt6::Test)
add_test(NAME scroll COMMAND tst_scroll)

qt_add_executable(tst_zoom tst_zoom.cpp)
target_compile_definitions(tst_zoom PRIVATE QML_DIR="${PROJECT_SOURCE_DIR}/src/app/qml")
target_link_libraries(tst_zoom PRIVATE Qt6::Quick Qt6::Test)
add_test(NAME zoom COMMAND tst_zoom)

qt_add_executable(tst_update
    tst_update.cpp
    "${PROJECT_SOURCE_DIR}/src/app/UpdateModel.h"
    "${PROJECT_SOURCE_DIR}/src/app/UpdateModel.cpp"
)
target_include_directories(tst_update PRIVATE "${PROJECT_SOURCE_DIR}/src/app")
target_compile_definitions(tst_update PRIVATE
    APP_VERSION="${PROJECT_VERSION}" CHANGELOG="${PROJECT_SOURCE_DIR}/CHANGELOG.md")
target_link_libraries(tst_update PRIVATE Qt6::Network Qt6::Test)
add_test(NAME update COMMAND tst_update)

# Startet das echte Programm mit leerem Datenordner und prüft, ob die Oberfläche lädt.
add_test(NAME app_starts
    COMMAND hausverwaltung
        --data-dir "${CMAKE_CURRENT_BINARY_DIR}/daten"
        --screenshot "${CMAKE_CURRENT_BINARY_DIR}/bilder"
)
set_tests_properties(app_starts PROPERTIES TIMEOUT 60)
if(UNIX AND NOT APPLE)
    set_tests_properties(letter input scroll zoom PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    set_tests_properties(app_starts PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()
