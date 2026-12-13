qt_add_executable(tst_houses tst_houses.cpp)
target_link_libraries(tst_houses PRIVATE core Qt6::Test)
add_test(NAME houses COMMAND tst_houses)

# Startet das echte Programm mit leerem Datenordner und prüft, ob die Oberfläche lädt.
add_test(NAME app_starts
    COMMAND nebenkosten
        --data-dir "${CMAKE_CURRENT_BINARY_DIR}/daten"
        --screenshot "${CMAKE_CURRENT_BINARY_DIR}/bilder"
)
set_tests_properties(app_starts PROPERTIES TIMEOUT 60)
if(UNIX AND NOT APPLE)
    set_tests_properties(app_starts PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()
