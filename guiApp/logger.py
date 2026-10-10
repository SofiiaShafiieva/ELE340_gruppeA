from datetime import datetime

from PyQt6.QtCore import QObject, pyqtSignal


class Logger(QObject):
    new_log_added = pyqtSignal(str)

    def __init__(self):
        super().__init__()

        self.log_history = ["[timestamp] [Level] [Message]"]

    def log(self, message: str, level: str = "INFO"):
        timestamp = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
        formatted_message = f"[{timestamp}] [{level.upper()}] [{message}]"

        self.log_history.append(formatted_message)
        self.new_log_added.emit(formatted_message)

    def get_all_logs(self):
        return "\n".join(self.log_history)


AppLogger = Logger()
