from PySide2 import QtCore, QtGui, QtWidgets


class Ui_CamelOption(object):
    def setupUi(self, CamelOption):
        CamelOption.setObjectName("CamelOption")
        CamelOption.resize(440, 240)

        self.verticalLayout = QtWidgets.QVBoxLayout(CamelOption)
        self.verticalLayout.setObjectName("verticalLayout")

        self.labelDescription = QtWidgets.QLabel(CamelOption)
        self.labelDescription.setWordWrap(True)
        self.labelDescription.setObjectName("labelDescription")
        self.verticalLayout.addWidget(self.labelDescription)

        self.groupBoxJoin = QtWidgets.QGroupBox(CamelOption)
        self.groupBoxJoin.setObjectName("groupBoxJoin")
        self.horizontalLayoutJoin = QtWidgets.QHBoxLayout(self.groupBoxJoin)
        self.horizontalLayoutJoin.setObjectName("horizontalLayoutJoin")
        self.labelJoinSeparator = QtWidgets.QLabel(self.groupBoxJoin)
        self.labelJoinSeparator.setObjectName("labelJoinSeparator")
        self.horizontalLayoutJoin.addWidget(self.labelJoinSeparator)
        self.lineEditJoinSeparator = QtWidgets.QLineEdit(self.groupBoxJoin)
        self.lineEditJoinSeparator.setObjectName("lineEditJoinSeparator")
        self.horizontalLayoutJoin.addWidget(self.lineEditJoinSeparator)
        self.verticalLayout.addWidget(self.groupBoxJoin)

        self.groupBoxSplit = QtWidgets.QGroupBox(CamelOption)
        self.groupBoxSplit.setObjectName("groupBoxSplit")
        self.horizontalLayoutSplit = QtWidgets.QHBoxLayout(self.groupBoxSplit)
        self.horizontalLayoutSplit.setObjectName("horizontalLayoutSplit")
        self.labelSplitSeparator = QtWidgets.QLabel(self.groupBoxSplit)
        self.labelSplitSeparator.setObjectName("labelSplitSeparator")
        self.horizontalLayoutSplit.addWidget(self.labelSplitSeparator)
        self.lineEditSplitSeparator = QtWidgets.QLineEdit(self.groupBoxSplit)
        self.lineEditSplitSeparator.setObjectName("lineEditSplitSeparator")
        self.horizontalLayoutSplit.addWidget(self.lineEditSplitSeparator)
        self.verticalLayout.addWidget(self.groupBoxSplit)

        spacerItem = QtWidgets.QSpacerItem(20, 40, QtWidgets.QSizePolicy.Minimum, QtWidgets.QSizePolicy.Expanding)
        self.verticalLayout.addItem(spacerItem)

        self.retranslateUi(CamelOption)
        QtCore.QMetaObject.connectSlotsByName(CamelOption)

    def retranslateUi(self, CamelOption):
        CamelOption.setWindowTitle(QtWidgets.QApplication.translate("CamelOption", "Camel", None, -1))
        self.labelDescription.setText(QtWidgets.QApplication.translate("CamelOption",
            "Converts text between different cases and formats. Type a command, "
            "press Tab, then type the text; the transformed result is copied to "
            "the clipboard.\n\n"
            "Commands: Camel, Lower, Upper, Title, Strip, Join, Split, Compat, Flip.",
            None, -1))
        self.groupBoxJoin.setTitle(QtWidgets.QApplication.translate("CamelOption", "Join", None, -1))
        self.labelJoinSeparator.setText(QtWidgets.QApplication.translate("CamelOption", "Separator:", None, -1))
        self.lineEditJoinSeparator.setToolTip(QtWidgets.QApplication.translate("CamelOption",
            "String inserted between lines by the Join command.", None, -1))
        self.groupBoxSplit.setTitle(QtWidgets.QApplication.translate("CamelOption", "Split", None, -1))
        self.labelSplitSeparator.setText(QtWidgets.QApplication.translate("CamelOption", "Separator:", None, -1))
        self.lineEditSplitSeparator.setToolTip(QtWidgets.QApplication.translate("CamelOption",
            "String the Split command breaks the text on.", None, -1))
