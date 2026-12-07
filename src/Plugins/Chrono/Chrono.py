# 0.2 Porting to Launchy 3.1.8
# 0.1 Allows to count from one time to another and provide result formatted for JIRA ;)

from datetime import datetime

try:
    from PySide2 import QtCore, QtGui, QtWidgets
    from PySide2.QtCore import QLocale
    from PySide2.QtWidgets import QWidget, QApplication
    from shiboken2 import wrapInstance, getCppPointer
except Exception as ex:
    try:
        from PySide6.QtWidgets import QWidget, QApplication
    except Exception as ex:
        print(f"Chrono, An error occurred: {ex}")

import launchy
from launchy import CatItem

from ChronoWidget import ChronoOption

class Chrono(launchy.Plugin):
    setting_dir = "Chrono/"

    # Every setting the plugin reads is listed here with its default, so a key
    # is never missing; the dict pre-fills self.settings and drives the read.
    default_settings = {
        # 0 = Full (2d 3h 4m 5s), 1 = JIRA (2d 3h 4m), 2 = Seconds (total).
        'format': 0,
        'copyToClipboard': True,
    }

    allowed_values = {
        'format': (0, 1, 2),
    }

    def __init__(self):
        launchy.Plugin.__init__(self)
        self.startTime = 0
        self.settings = dict(Chrono.default_settings)

    def init(self):
        self.__readSettings()

    def getName(self):
        return "Chrono"

    def setPath(self, path):
        self.path = path

    def getIcon(self):
        return self.path + "/chrono.png"

    def getLabels(self, inputDataList):
        if len(inputDataList) > 1:
            return
        
        inputText = inputDataList[0].getText().lower()
        if inputText == "start" or inputText:
            inputDataList[0].setLabel(self.getName())

    def getResults(self, inputDataList, resultsList):
        if len(inputDataList) > 1:
            return

        if not inputDataList[0].hasLabel(self.getName()):
            return
        
        finalUrl = " "
        finalName = " "
        isTemplate = False
        
        inputText = inputDataList[0].getText().lower()
        if inputText == "start":
            isTemplate = True
            finalName = "Start"
            finalUrl = "Start"
        elif inputText == "stop":
            isTemplate = True
            finalName = "Stop"
            finalUrl = self.getElapsedTime()

        if isTemplate == True:
            resultsList.push_back(CatItem(finalUrl, finalName,
                                          self.getName(), self.getIcon()))

    def getCatalog(self, resultsList):
        pass

    def getStartTime(self):
        return(self.startTime)
    
    def setStartTime(self):
        self.startTime = datetime.now()
    
    def stopStartTime(self):
        self.startTime = 0

    def getElapsedTime(self):
        if self.getStartTime() == 0:
            return "..."

        diff = datetime.now() - self.getStartTime()
        total_seconds = int(diff.total_seconds())

        if self.settings['format'] == 2:
            return str(total_seconds)

        days, remainder = divmod(total_seconds, 86400)
        hours, remainder = divmod(remainder, 3600)
        minutes, seconds = divmod(remainder, 60)

        parts = []
        if days:
            parts.append("{0}d".format(days))
        if hours:
            parts.append("{0}h".format(hours))
        if minutes:
            parts.append("{0}m".format(minutes))
        # JIRA drops the seconds; Full keeps them.
        if self.settings['format'] != 1 and seconds:
            parts.append("{0}s".format(seconds))

        if not parts:
            return "0m" if self.settings['format'] == 1 else "0s"
        return " ".join(parts)

    def launchItem(self, inputDataList, catItem):
        # Check command and count elapsed time
        catItem = inputDataList[-1].getTopResult()
        command = catItem.fullPath()
        elapsedTime = "0"
        
        if command == "Start":
            self.setStartTime()
        else:
            elapsedTime = self.getElapsedTime()
            self.stopStartTime()
        
        if self.settings['copyToClipboard']:
            QApplication.clipboard().setText(elapsedTime)

    def launchyShow(self):
        pass

    def launchyHide(self):
        pass

    def doDialog(self, parentWidgetPtr):
        parentWidget = wrapInstance(parentWidgetPtr, QWidget)
        self.widget = ChronoOption(parentWidget, self.setting_dir, self.settings)
        return getCppPointer(self.widget)[0]

    def endDialog(self, accept):
        self.widget.hide()
        if accept:
            self.widget.writeSettings()
            self.__readSettings()
        del self.widget
        self.widget = None

    def __readSettings(self):
        for key, default in Chrono.default_settings.items():
            self.settings[key] = self.__readSetting(key, default)

    def __readSetting(self, key, default):
        raw = launchy.settings.value(self.setting_dir + key, default)
        if raw is None:
            return default

        if isinstance(default, bool):
            return self.__asBool(raw, default)

        value = self.__asInt(raw, default)

        allowed = Chrono.allowed_values.get(key)
        if allowed is not None and value not in allowed:
            return default

        return value

    @staticmethod
    def __asBool(raw, default):
        if isinstance(raw, bool):
            return raw
        if isinstance(raw, (int, float)):
            return bool(raw)

        text = str(raw).strip().lower()
        if text in ('true', '1', 'yes', 'on'):
            return True
        if text in ('false', '0', 'no', 'off', ''):
            return False

        return default

    @staticmethod
    def __asInt(raw, default):
        if isinstance(raw, bool):
            return default

        try:
            return int(raw)
        except (TypeError, ValueError):
            pass

        try:
            return int(str(raw).strip())
        except (TypeError, ValueError):
            return default

def getPlugin():
    return Chrono
