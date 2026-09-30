from PyQt6.QtWidgets import QWidget, QLabel, QVBoxLayout
from PyQt6.QtGui import QFont

class DashboardPage(QWidget):
    def __init__(self) -> None:
        super().__init__()
        layout = QVBoxLayout()
        
        title = QLabel("System Dashboard")
        title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        layout.addWidget(title)
        
        layout.addWidget(QLabel("Welcome back! Here is your quick data overview..."))
        layout.addStretch()
        
        self.setLayout(layout)

if __name__ =='__main__':
    print("This file is not main to be run")
