import sys

from PyQt6.QtCore import QSize, Qt
from PyQt6.QtGui import QAction, QIcon, QPixmap
from PyQt6.QtWidgets import (
    QApplication,
    QLabel,
    QMainWindow,
    QStackedWidget,
    QTextEdit,
    QToolBar,
)

from logger import Logger
from modbus import ModBusWorker
from pages.dashboard import DashboardPage
from pages.distance_page import DistancePage
from pages.logg_page import LoggPage
from pages.settings_page import SettingPage


class MainCustomWindow(QMainWindow):
    def __init__(self):
        super().__init__()

        # Define window characteristics
        self.setWindowTitle("ELE340 Grensesnitt app")
        self.resize(1200, 800)
        self.AppLogger = Logger()
        self.ModBusThread = ModBusWorker(self.AppLogger)
        # Start opp sidene
        self.distance_page = DistancePage(self.ModBusThread, self.AppLogger)
        self.dashboard_page = DashboardPage(self.ModBusThread, self.AppLogger)
        self.settings_page = SettingPage(self.ModBusThread, self.AppLogger)
        self.logg_page = LoggPage(self.AppLogger)
        # 1. Create the toolbar
        sidebar = QToolBar("Navigation", self)
        self.addToolBar(Qt.ToolBarArea.LeftToolBarArea, sidebar)
        sidebar.setMovable(False)
        sidebar.setToolButtonStyle(
            Qt.ToolButtonStyle.ToolButtonTextUnderIcon
        )  # Text + Icon layout
        sidebar.setIconSize(QSize(32, 32))
        # Sidebar styling
        sidebar.setStyleSheet("""
            QToolButton {
                font-size: 16px;
                font-weight: bold;
                padding: 15px 25px;
                margin: 5px;
                width: 130px;
                text-align: left;
            }
            QToolButton:hover {
                color: #50E33F;
                border-radius: 6px;
            }
            QToolButton:checked {
                color: #00AA00;
                background-color: #E8F5E9;
                border-radius: 6px;
            }
        """)

        # Registrer knappene og hva de gjør når de blir klikket
        logolabel = QLabel()
        logo_pixmap = QPixmap("logo.png")
        scaled_logo = logo_pixmap.scaledToWidth(
            180, Qt.TransformationMode.SmoothTransformation
        )
        logolabel.setPixmap(scaled_logo)
        logolabel.setAlignment(Qt.AlignmentFlag.AlignCenter)
        logolabel.setStyleSheet("margin-top:10px")
        sidebar.addWidget(logolabel)

        self.action_distance = QAction("Regulering", self)
        self.action_distance.setCheckable(True)
        self.action_distance.triggered.connect(lambda: (
            self.main_pages.setCurrentIndex(0),
            self.update_nav_buttons(self.action_distance)
            ))
        sidebar.addAction(self.action_distance)

        self.action_home = QAction("Akselerometer", self)
        self.action_home.setCheckable(True)
        self.action_home.triggered.connect(lambda: (
            self.main_pages.setCurrentIndex(1),
            self.update_nav_buttons(self.action_home)
            ))
        sidebar.addAction(self.action_home)

        self.action_settings = QAction("Instillinger", self)
        self.action_settings.setCheckable(True)
        self.action_settings.triggered.connect(lambda: (
            self.main_pages.setCurrentIndex(2), 
            self.update_nav_buttons(self.action_settings)
            )
        )
        sidebar.addAction(self.action_settings)

        self.action_logg = QAction("Logg", self)
        self.action_logg.setCheckable(True)
        self.action_logg.triggered.connect(lambda:(
            self.main_pages.setCurrentIndex(3),
            self.update_nav_buttons(self.action_logg)
            )
        )
        sidebar.addAction(self.action_logg)

        # Main placeholder area
        self.central_widget = QTextEdit()
        self.main_pages = QStackedWidget()
        self.setCentralWidget(self.main_pages)

        # Legg sidene til i stackwidgeten
        self.main_pages.addWidget(self.distance_page)
        self.main_pages.addWidget(self.dashboard_page)
        self.main_pages.addWidget(self.settings_page)
        self.main_pages.addWidget(self.logg_page)

            
    def update_nav_buttons(self, active_action):
        actions = [
            self.action_distance,
            self.action_home,
            self.action_settings,
            self.action_logg,
        ]

        for action in actions:
            action.setChecked(False)

        active_action.setChecked(True)       

    def closeEvent(self, event):
        print("Closing application... stopping threads.")

        # Signal the thread loop to stop
        self.ModBusThread.stop()

        # Wait up to 2000 milliseconds for the thread to actually finish
        if not self.ModBusThread.wait(2000):
            print("Thread didn't finish in time! Forcing termination.")
            self.ModBusThread.terminate()
            self.ModBusThread.wait()

        # Accept the close event to let the window close
        event.accept()



if __name__ == "__main__":
    # 1. Initialize the application handler
    app = QApplication(sys.argv)

    app.setWindowIcon(QIcon("./logo.png"))

    MainWindow = MainCustomWindow()
    MainWindow.show()

    # 3. Start the event loop and pass the exit code back to the system
    sys.exit(app.exec())
