from PyQt6.QtGui import QFont
from PyQt6.QtWidgets import QLabel, QPlainTextEdit, QPushButton, QVBoxLayout, QWidget, QHBoxLayout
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
        self.console.setStyleSheet("background-color: #1e1e1e; color: white;")
        layout.addWidget(self.console)

        # Pull logs already happened and put into console
        # scroll to bottom
        #        self.scrollToBottom()
        # Connect changes in logg to a function
        AppLogger.new_log_added.connect(self.handleAppend)

        # Export and pull button
        self.btn_box = QHBoxLayout()
        self.export_btn = QPushButton("Export to csv")
        self.pull_button = QPushButton("Pull from Node")
        self.btn_box.addStretch()
        self.btn_box.addWidget(self.export_btn)
        self.btn_box.addWidget(self.pull_button)

        layout.addLayout(self.btn_box)

        self.setLayout(layout)


    def handleAppend(self, formatted_message):
        self.console.appendPlainText(formatted_message)
       # self.scrollToBottom()
        

    def scrollToBottom(self):
        scrollbar = self.console.verticalScrollBar()
        scrollbar.setValue(scrollbar.maximum())

if __name__ =='__main__':
    print("This file is not main to be run")
