from PySide2 import QtCore, QtGui, QtWidgets
from PySide2.QtWidgets import QWidget

import launchy

from ui_chrono import Ui_ChronoOption


class ChronoOption(QWidget):
    def __init__(self, parent=None, setting_dir=None, settings=None):
        QWidget.__init__(self, parent)
        self.ui = Ui_ChronoOption()
        self.ui.setupUi(self)
        self.setting_dir = setting_dir
        self.settings = settings
        self.__initFromSettings()

    def __initFromSettings(self):
        fmt = self.settings['format']
        if fmt == 1:
            self.ui.radioButtonFormatJira.setChecked(True)
        elif fmt == 2:
            self.ui.radioButtonFormatSeconds.setChecked(True)
        else:
            self.ui.radioButtonFormatFull.setChecked(True)

        self.ui.checkBoxCopyToClipboard.setChecked(self.settings['copyToClipboard'])

    def writeSettings(self):
        fmt = 0
        if self.ui.radioButtonFormatJira.isChecked():
            fmt = 1
        elif self.ui.radioButtonFormatSeconds.isChecked():
            fmt = 2

        launchy.settings.setValue(self.setting_dir + 'format', fmt)
        launchy.settings.setValue(self.setting_dir + 'copyToClipboard',
                                  self.ui.checkBoxCopyToClipboard.isChecked())
