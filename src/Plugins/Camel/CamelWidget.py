from PySide2 import QtCore, QtGui, QtWidgets
from PySide2.QtWidgets import QWidget

import launchy

from ui_camel import Ui_CamelOption


class CamelOption(QWidget):
    def __init__(self, parent=None, setting_dir=None, settings=None):
        QWidget.__init__(self, parent)
        self.ui = Ui_CamelOption()
        self.ui.setupUi(self)
        self.setting_dir = setting_dir
        self.settings = settings
        self.__initFromSettings()

    def __initFromSettings(self):
        self.ui.lineEditJoinSeparator.setText(self.settings['joinSeparator'])
        self.ui.lineEditSplitSeparator.setText(self.settings['splitSeparator'])

    def writeSettings(self):
        launchy.settings.setValue(self.setting_dir + 'joinSeparator',
                                  self.ui.lineEditJoinSeparator.text())
        launchy.settings.setValue(self.setting_dir + 'splitSeparator',
                                  self.ui.lineEditSplitSeparator.text())
