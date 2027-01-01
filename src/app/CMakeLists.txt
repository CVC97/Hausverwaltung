qt_add_executable(hausverwaltung
    main.cpp
    BackupModel.h BackupModel.cpp
    ConflictModel.h ConflictModel.cpp
    IncomeModel.h IncomeModel.cpp
    IncomeTable.h IncomeTable.cpp
    InputRule.h InputRule.cpp
    ListModel.h ListModel.cpp
    Models.h Models.cpp
    StatementModels.h StatementModels.cpp
    Letter.h Letter.cpp
    LetterModels.h LetterModels.cpp
    NavigationModel.h NavigationModel.cpp
    PdfPage.h
    PdfTable.h PdfTable.cpp
    UpdateModel.h UpdateModel.cpp
    WaterModel.h WaterModel.cpp
    WaterTable.h WaterTable.cpp
)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# Ohne diese Aliase lägen die Dateien im Modul unter qml/.
set(qml_files
    qml/Main.qml
    qml/Theme.qml
    qml/AppButton.qml
    qml/AppComboBox.qml
    qml/AppScrollBar.qml
    qml/AppTextField.qml
    qml/BillingRow.qml
    qml/BulletPoint.qml
    qml/ButtonPanel.qml
    qml/ButtonRow.qml
    qml/Breadcrumbs.qml
    qml/CheckLine.qml
    qml/ChoiceButton.qml
    qml/ChoiceRow.qml
    qml/ConfirmDialog.qml
    qml/ConflictsPage.qml
    qml/ContextMenu.qml
    qml/DataPage.qml
    qml/ErrorNote.qml
    qml/HandCursor.qml
    qml/HeadPage.qml
    qml/HelpPanel.qml
    qml/HelpTexts.qml
    qml/Icon.qml
    qml/IconButton.qml
    qml/IncomeView.qml
    qml/Logo.qml
    qml/MenuBar.qml
    qml/NavigationItem.qml
    qml/PageHeader.qml
    qml/ScrollPage.qml
    qml/SectionHeader.qml
    qml/Sidebar.qml
    qml/ItemList.qml
    qml/FormPage.qml
    qml/FormSection.qml
    qml/ListContent.qml
    qml/ListPage.qml
    qml/HouseForm.qml
    qml/HousePage.qml
    qml/LandlordForm.qml
    qml/ApartmentForm.qml
    qml/TenancyForm.qml
    qml/TenancyPage.qml
    qml/TenantHead.qml
    qml/StatementForm.qml
    qml/Tip.qml
    qml/UpdatePanel.qml
    qml/WaterForm.qml
    qml/WaterPage.qml
    qml/WheelScroll.qml
    qml/YearBar.qml
    qml/Zoom.qml
)
foreach(file IN LISTS qml_files)
    get_filename_component(name "${file}" NAME)
    set_source_files_properties("${file}" PROPERTIES QT_RESOURCE_ALIAS "${name}")
endforeach()

qt_add_qml_module(hausverwaltung
    URI Hausverwaltung
    QML_FILES ${qml_files}
)

qt_add_resources(hausverwaltung fonts
    PREFIX /fonts
    BASE "${PROJECT_SOURCE_DIR}/assets/fonts"
    FILES
        "${PROJECT_SOURCE_DIR}/assets/fonts/Inter-Regular.otf"
        "${PROJECT_SOURCE_DIR}/assets/fonts/Inter-SemiBold.otf"
)

qt_add_resources(hausverwaltung logo
    PREFIX /logo
    BASE "${PROJECT_SOURCE_DIR}/assets/logo"
    FILES "${PROJECT_SOURCE_DIR}/assets/logo/logo.png"
)

qt_add_resources(hausverwaltung changelog
    PREFIX /
    BASE "${PROJECT_SOURCE_DIR}"
    FILES "${PROJECT_SOURCE_DIR}/CHANGELOG.md"
)

if(WIN32)
    target_sources(hausverwaltung PRIVATE app.rc) # Symbol der .exe-Datei
endif()

target_compile_definitions(hausverwaltung PRIVATE APP_VERSION="${PROJECT_VERSION}")
target_link_libraries(hausverwaltung PRIVATE core qrcodegen Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickTemplates2)
set_target_properties(hausverwaltung PROPERTIES WIN32_EXECUTABLE TRUE)
if(NOT WIN32)
    # Der Scan wird nur für den Windows-Installer gebraucht und erzeugt sonst Fehlalarme.
    set_target_properties(hausverwaltung PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
endif()

install(TARGETS hausverwaltung RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

if(WIN32)
    # Legt alle benötigten Qt- und Laufzeit-Dateien neben das Programm.
    qt_generate_deploy_qml_app_script(
        TARGET hausverwaltung
        OUTPUT_SCRIPT deploy_script
        NO_COMPILER_RUNTIME
        # Gebraucht wird nur SQLite. Die anderen Treiber verlangen fremde Datenbank-Programme.
        EXCLUDE_PLUGINS qsqlibase qsqlmimer qsqloci qsqlodbc qsqlpsql
    )
    install(SCRIPT "${deploy_script}")

    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${CMAKE_INSTALL_BINDIR}")
    include(InstallRequiredSystemLibraries)
endif()
