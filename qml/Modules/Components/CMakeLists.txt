qt_add_library(Components STATIC)

qt_add_qml_module(Components
  URI Components
  VERSION 1.0
  ${QML_OPTIONS}
  OUTPUT_DIRECTORY "${QT_QML_OUTPUT_DIRECTORY}/Components"
  IMPORTS
    Styles
  NO_PLUGIN
  QML_FILES
    QxBusyIndicator.qml
    QxButton.qml
    QxCheckBox.qml
    QxComboBox.qml
    QxCollapsibleSection.qml
    QxGroupBox.qml
    QxHField.qml
    QxLed.qml
    QxPanel.qml
    QxPropertiesPanel.qml
    QxProgressBar.qml
    QxScrollView.qml
    QxSpinBox.qml
    QxSwitch.qml
    QxTextInput.qml
    QxToolButton.qml
    QxVField.qml
)

target_link_libraries(Components
  PRIVATE
    Qt6::Qml
    Styles
)
