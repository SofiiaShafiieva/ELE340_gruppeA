from PyQt6.QtGui import QFont
from PyQt6.QtWidgets import (
    QFileDialog,
    QHBoxLayout,
    QLabel,
    QMessageBox,
    QPlainTextEdit,
    QPushButton,
    QVBoxLayout,
    QWidget,
)

from logger import AppLogger


class LoggPage(QWidget):
    def __init__(self) -> None:
        super().__init__()
        layout = QVBoxLayout()

        title = QLabel("Loggsiden")
        title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        layout.addWidget(title)

        # Logg box
        self.console = QPlainTextEdit()
        self.console.setPlainText(AppLogger.get_all_logs())
        self.console.setReadOnly(True)
        self.console.setMaximumBlockCount(500)
        self.console.setStyleSheet(
            "background-color: #1e1e1e; color: white; border-radius:10px; border:1px solid #444444"
        )
        layout.addWidget(self.console)

        # Pull logs already happened and put into console
        # scroll to bottom
        #        self.scrollToBottom()
        # Connect changes in logg to a function
        AppLogger.new_log_added.connect(self.handleAppend)

        # Export and pull button
        self.btn_box = QHBoxLayout()
        self.export_btn = QPushButton("Export to txt")
        self.export_btn.clicked.connect(self.handleExport)
        self.pull_button = QPushButton("Pull from Node")
        self.btn_box.addStretch()
        self.btn_box.addWidget(self.export_btn)
        self.btn_box.addWidget(self.pull_button)

        layout.addLayout(self.btn_box)

        self.setLayout(layout)

    def handleAppend(self, formatted_message):
        self.console.appendPlainText(formatted_message)
        self.scrollToBottom()

    def handleExport(self):
        filepath, _ = QFileDialog.getSaveFileName(
            self, "Save Log File", "serial_log.txt", "Text Files (*.txt)"
        )
        if not filepath:
            return
        try:
            with open(filepath, mode="w", encoding="utf-8") as log_file:
                log_file.write(AppLogger.get_all_logs())

            QMessageBox.information(
                self, "Success", f"Logfiled saved to location:\n {filepath}"
            )
        except Exception as e:
            QMessageBox.critical(
                self, "Failed", f"Failed to save file to location:\n {filepath}"
            )

    def scrollToBottom(self):
        scrollbar = self.console.verticalScrollBar()
        scrollbar.setValue(scrollbar.maximum())


if __name__ == "__main__":
    print("This file is not main to be run")
