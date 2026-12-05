from PySide2 import QtCore, QtGui, QtWidgets


class Ui_WeekNumOption(object):
    def setupUi(self, WeekNumOption):
        WeekNumOption.setObjectName("WeekNumOption")
        WeekNumOption.resize(360, 150)

        self.verticalLayout = QtWidgets.QVBoxLayout(WeekNumOption)
        self.verticalLayout.setObjectName("verticalLayout")

        self.groupBoxWeekStart = QtWidgets.QGroupBox(WeekNumOption)
        self.groupBoxWeekStart.setObjectName("groupBoxWeekStart")
        self.horizontalLayoutWeekStart = QtWidgets.QHBoxLayout(self.groupBoxWeekStart)
        self.horizontalLayoutWeekStart.setObjectName("horizontalLayoutWeekStart")
        self.radioButtonWeekStartMonday = QtWidgets.QRadioButton(self.groupBoxWeekStart)
        self.radioButtonWeekStartMonday.setChecked(True)
        self.radioButtonWeekStartMonday.setObjectName("radioButtonWeekStartMonday")
        self.horizontalLayoutWeekStart.addWidget(self.radioButtonWeekStartMonday)
        self.radioButtonWeekStartSunday = QtWidgets.QRadioButton(self.groupBoxWeekStart)
        self.radioButtonWeekStartSunday.setObjectName("radioButtonWeekStartSunday")
        self.horizontalLayoutWeekStart.addWidget(self.radioButtonWeekStartSunday)
        self.verticalLayout.addWidget(self.groupBoxWeekStart)

        self.groupBoxDateFormat = QtWidgets.QGroupBox(WeekNumOption)
        self.groupBoxDateFormat.setObjectName("groupBoxDateFormat")
        self.horizontalLayoutDateFormat = QtWidgets.QHBoxLayout(self.groupBoxDateFormat)
        self.horizontalLayoutDateFormat.setObjectName("horizontalLayoutDateFormat")
        self.radioButtonDateFormatLocalized = QtWidgets.QRadioButton(self.groupBoxDateFormat)
        self.radioButtonDateFormatLocalized.setChecked(True)
        self.radioButtonDateFormatLocalized.setObjectName("radioButtonDateFormatLocalized")
        self.horizontalLayoutDateFormat.addWidget(self.radioButtonDateFormatLocalized)
        self.radioButtonDateFormatIso = QtWidgets.QRadioButton(self.groupBoxDateFormat)
        self.radioButtonDateFormatIso.setObjectName("radioButtonDateFormatIso")
        self.horizontalLayoutDateFormat.addWidget(self.radioButtonDateFormatIso)
        self.verticalLayout.addWidget(self.groupBoxDateFormat)

        spacerItem = QtWidgets.QSpacerItem(20, 40, QtWidgets.QSizePolicy.Minimum, QtWidgets.QSizePolicy.Expanding)
        self.verticalLayout.addItem(spacerItem)

        self.retranslateUi(WeekNumOption)
        QtCore.QMetaObject.connectSlotsByName(WeekNumOption)

    def retranslateUi(self, WeekNumOption):
        WeekNumOption.setWindowTitle(QtWidgets.QApplication.translate("WeekNumOption", "Week Number", None, -1))
        self.groupBoxWeekStart.setTitle(QtWidgets.QApplication.translate("WeekNumOption", "First day of week", None, -1))
        self.radioButtonWeekStartMonday.setText(QtWidgets.QApplication.translate("WeekNumOption", "Monday", None, -1))
        self.radioButtonWeekStartSunday.setText(QtWidgets.QApplication.translate("WeekNumOption", "Sunday", None, -1))
        self.groupBoxDateFormat.setTitle(QtWidgets.QApplication.translate("WeekNumOption", "Date format", None, -1))
        self.radioButtonDateFormatLocalized.setText(QtWidgets.QApplication.translate("WeekNumOption", "Localized (5/12)", None, -1))
        self.radioButtonDateFormatIso.setText(QtWidgets.QApplication.translate("WeekNumOption", "ISO (2026-12-05)", None, -1))
