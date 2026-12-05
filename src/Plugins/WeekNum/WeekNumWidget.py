from PySide2 import QtCore, QtGui, QtWidgets
from PySide2.QtWidgets import QWidget

import launchy

from ui_weeknum import Ui_WeekNumOption


class WeekNumOption(QWidget):
    def __init__(self, parent=None, setting_dir=None, settings=None):
        QWidget.__init__(self, parent)
        self.ui = Ui_WeekNumOption()
        self.ui.setupUi(self)
        self.setting_dir = setting_dir
        self.settings = settings
        self.__initFromSettings()

    def __initFromSettings(self):
        if self.settings['weekStartsOn'] == 1:
            self.ui.radioButtonWeekStartSunday.setChecked(True)
        else:
            self.ui.radioButtonWeekStartMonday.setChecked(True)

        if self.settings['dateFormat'] == 1:
            self.ui.radioButtonDateFormatIso.setChecked(True)
        else:
            self.ui.radioButtonDateFormatLocalized.setChecked(True)

    def writeSettings(self):
        week_starts_on = 1 if self.ui.radioButtonWeekStartSunday.isChecked() else 0
        date_format = 1 if self.ui.radioButtonDateFormatIso.isChecked() else 0

        launchy.settings.setValue(self.setting_dir + 'weekStartsOn', week_starts_on)
        launchy.settings.setValue(self.setting_dir + 'dateFormat', date_format)
