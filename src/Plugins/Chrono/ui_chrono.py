from PySide2 import QtCore, QtGui, QtWidgets


class Ui_ChronoOption(object):
    def setupUi(self, ChronoOption):
        ChronoOption.setObjectName("ChronoOption")
        ChronoOption.resize(440, 260)

        self.verticalLayout = QtWidgets.QVBoxLayout(ChronoOption)
        self.verticalLayout.setObjectName("verticalLayout")

        self.labelDescription = QtWidgets.QLabel(ChronoOption)
        self.labelDescription.setWordWrap(True)
        self.labelDescription.setObjectName("labelDescription")
        self.verticalLayout.addWidget(self.labelDescription)

        self.groupBoxFormat = QtWidgets.QGroupBox(ChronoOption)
        self.groupBoxFormat.setObjectName("groupBoxFormat")
        self.verticalLayoutFormat = QtWidgets.QVBoxLayout(self.groupBoxFormat)
        self.verticalLayoutFormat.setObjectName("verticalLayoutFormat")
        self.radioButtonFormatFull = QtWidgets.QRadioButton(self.groupBoxFormat)
        self.radioButtonFormatFull.setChecked(True)
        self.radioButtonFormatFull.setObjectName("radioButtonFormatFull")
        self.verticalLayoutFormat.addWidget(self.radioButtonFormatFull)
        self.radioButtonFormatJira = QtWidgets.QRadioButton(self.groupBoxFormat)
        self.radioButtonFormatJira.setObjectName("radioButtonFormatJira")
        self.verticalLayoutFormat.addWidget(self.radioButtonFormatJira)
        self.radioButtonFormatSeconds = QtWidgets.QRadioButton(self.groupBoxFormat)
        self.radioButtonFormatSeconds.setObjectName("radioButtonFormatSeconds")
        self.verticalLayoutFormat.addWidget(self.radioButtonFormatSeconds)
        self.verticalLayout.addWidget(self.groupBoxFormat)

        self.checkBoxCopyToClipboard = QtWidgets.QCheckBox(ChronoOption)
        self.checkBoxCopyToClipboard.setObjectName("checkBoxCopyToClipboard")
        self.verticalLayout.addWidget(self.checkBoxCopyToClipboard)

        spacerItem = QtWidgets.QSpacerItem(20, 40, QtWidgets.QSizePolicy.Minimum, QtWidgets.QSizePolicy.Expanding)
        self.verticalLayout.addItem(spacerItem)

        self.retranslateUi(ChronoOption)
        QtCore.QMetaObject.connectSlotsByName(ChronoOption)

    def retranslateUi(self, ChronoOption):
        ChronoOption.setWindowTitle(QtWidgets.QApplication.translate("ChronoOption", "Chrono", None, -1))
        self.labelDescription.setText(QtWidgets.QApplication.translate("ChronoOption",
            "Chrono is a simple stopwatch. Type 'start' to begin timing, then "
            "'stop' to copy the elapsed time to the clipboard.",
            None, -1))
        self.groupBoxFormat.setTitle(QtWidgets.QApplication.translate("ChronoOption", "Time format", None, -1))
        self.radioButtonFormatFull.setText(QtWidgets.QApplication.translate("ChronoOption", "Full (2d 3h 4m 5s)", None, -1))
        self.radioButtonFormatJira.setText(QtWidgets.QApplication.translate("ChronoOption", "JIRA (2d 3h 4m)", None, -1))
        self.radioButtonFormatSeconds.setText(QtWidgets.QApplication.translate("ChronoOption", "Seconds (total)", None, -1))
        self.checkBoxCopyToClipboard.setText(QtWidgets.QApplication.translate("ChronoOption", "Copy result to clipboard", None, -1))
