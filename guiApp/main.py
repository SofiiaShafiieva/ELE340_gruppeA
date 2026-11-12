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

from modbus import ModBusThread
from pages.dashboard import DashboardPage
from pages.distance_page import DistancePage
from pages.logg_page import LoggPage
from pages.settings_page import SettingPage


class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()

        # Define window characteristics
        self.setWindowTitle("ELE340 Grensesnitt app")
        self.resize(1200, 800)

        # Start opp sidene
        self.distance_page = DistancePage()
        self.dashboard_page = DashboardPage()
        self.settings_page = SettingPage()
        self.logg_page = LoggPage()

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
                background-color: #e0e0e0;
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

        action_distance = QAction("Regulering", self)
        action_distance.triggered.connect(lambda: self.main_pages.setCurrentIndex(0))
        sidebar.addAction(action_distance)

        action_home = QAction("Akselerometer", self)
        action_home.triggered.connect(lambda: self.main_pages.setCurrentIndex(1))
        sidebar.addAction(action_home)

        action_settings = QAction("Instillinger", self)
        action_settings.triggered.connect(lambda: self.main_pages.setCurrentIndex(2))
        sidebar.addAction(action_settings)

        action_settings = QAction("Logg", self)
        action_settings.triggered.connect(lambda: self.main_pages.setCurrentIndex(3))
        sidebar.addAction(action_settings)

        # Main placeholder area
        self.central_widget = QTextEdit()
        self.main_pages = QStackedWidget()
        self.setCentralWidget(self.main_pages)

        # Legg sidene til i stackwidgeten
        self.main_pages.addWidget(self.distance_page)
        self.main_pages.addWidget(self.dashboard_page)
        self.main_pages.addWidget(self.settings_page)
        self.main_pages.addWidget(self.logg_page)

    def closeEvent(self, event):
        print("Closing application... stopping threads.")

        # Signal the thread loop to stop
        ModBusThread.stop()

        # Wait up to 2000 milliseconds for the thread to actually finish
        if not ModBusThread.wait(2000):
            print("Thread didn't finish in time! Forcing termination.")
            ModBusThread.terminate()
            ModBusThread.wait()

        # Accept the close event to let the window close
        event.accept()


if __name__ == "__main__":
    # 1. Initialize the application handler
    app = QApplication(sys.argv)

    app.setWindowIcon(QIcon("./logo.png"))
    # 2. Instantiate and display the main interface window
    window = MainWindow()
    window.show()

    # 3. Start the event loop and pass the exit code back to the system
    sys.exit(app.exec())
