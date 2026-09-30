from PyQt6.QtWidgets import QWidget, QLabel, QVBoxLayout
from PyQt6.QtGui import QFont

class LoggPage(QWidget):
    def __init__(self) -> None:
        super().__init__()
        layout = QVBoxLayout()
        
        title = QLabel("Loggsiden")
        title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        layout.addWidget(title)
        
        layout.addWidget(QLabel("Her kommer en logg og muligheten til å hente ut den fra u"))
        layout.addStretch()
        
        self.setLayout(layout)

if __name__ =='__main__':
    print("This file is not main to be run")
