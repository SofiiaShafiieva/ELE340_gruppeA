from PyQt6.QtCore import QObject, pyqtSignal
from logger import AppLogger

class Connection(QObject):
    serial_connection_changed = pyqtSignal(bool)
    def __init__(self):
        super().__init__()
        self.connected = False


    def connect_to_serial(self, connected:bool):
        if self.connected != connected:
            AppLogger.log("Connected!!!")
            self.connected = connected
            self.serial_connection_changed.emit(connected)

NodeConnection = Connection()
