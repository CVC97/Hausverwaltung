qt_add_executable(nebenkosten
    main.cpp
    HouseModel.h HouseModel.cpp
)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# Ohne diese Aliase lägen die Dateien im Modul unter qml/.
set(qml_files
    qml/Main.qml
    qml/Theme.qml
    qml/AppButton.qml
    qml/AppTextField.qml
    qml/HousesPage.qml
    qml/NewHousePage.qml
)
foreach(file IN LISTS qml_files)
    get_filename_component(name "${file}" NAME)
    set_source_files_properties("${file}" PROPERTIES QT_RESOURCE_ALIAS "${name}")
endforeach()

qt_add_qml_module(nebenkosten
    URI Nebenkosten
    QML_FILES ${qml_files}
)

qt_add_resources(nebenkosten fonts
    PREFIX /fonts
    BASE "${PROJECT_SOURCE_DIR}/assets/fonts"
    FILES
        "${PROJECT_SOURCE_DIR}/assets/fonts/Inter-Regular.otf"
        "${PROJECT_SOURCE_DIR}/assets/fonts/Inter-SemiBold.otf"
)

target_compile_definitions(nebenkosten PRIVATE APP_VERSION="${PROJECT_VERSION}")
target_link_libraries(nebenkosten PRIVATE core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickTemplates2)
set_target_properties(nebenkosten PROPERTIES WIN32_EXECUTABLE TRUE)
if(NOT WIN32)
    # Der Scan wird nur für den Windows-Installer gebraucht und erzeugt sonst Fehlalarme.
    set_target_properties(nebenkosten PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
endif()

install(TARGETS nebenkosten RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

if(WIN32)
    # Legt alle benötigten Qt- und Laufzeit-Dateien neben das Programm.
    qt_generate_deploy_qml_app_script(
        TARGET nebenkosten
        OUTPUT_SCRIPT deploy_script
        NO_COMPILER_RUNTIME
    )
    install(SCRIPT "${deploy_script}")

    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${CMAKE_INSTALL_BINDIR}")
    include(InstallRequiredSystemLibraries)
endif()
