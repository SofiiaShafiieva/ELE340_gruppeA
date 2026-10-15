from PyQt6.QtGui import QFont
from PyQt6.QtWidgets import (
    QComboBox,
    QFormLayout,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QPushButton,
    QWidget,
)
from serial.tools import list_ports

from connection import NodeConnection
from logger import AppLogger
from modbus import ModBusThread


class SettingPage(QWidget):
    def __init__(self) -> None:
        super().__init__()
        main_layout = QGridLayout()
        title = QLabel("System Instillinger")
        title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        main_layout.addWidget(title, 0, 0, 1, 12)
        self.connected = False

        # PID
        pid_form_layout = QFormLayout()
        self.pid_label = QLabel("PID - Parameters")
        self.p_ledd = QLineEdit("Default")
        self.i_ledd = QLineEdit("Demo")
        self.d_ledd = QLineEdit("Yuuuuuo!!!")

        # 3. Add rows to the form (Label, Input Widget)
        pid_form_layout.addRow(self.pid_label)
        pid_form_layout.addRow("P:", self.p_ledd)
        pid_form_layout.addRow("I: ", self.i_ledd)
        pid_form_layout.addRow("D: ", self.d_ledd)

        main_layout.addLayout(pid_form_layout, 1, 0, 5, 6)

        # Connection
        connection_form_layout = QFormLayout()
        self.connection_label = QLabel(f"Connection status: {self.connected}")
        self.connection_label.setStyleSheet("QLabel {color:red}")

        self.connection_port = QComboBox()
        self.populatePortList()

        self.connection_baudrate = QLineEdit("115200")

        self.connect_btn = QPushButton("Connect")
        self.connect_btn.clicked.connect(self.handleConnect)

        self.disconnect_btn = QPushButton("Disconnect")
        self.disconnect_btn.clicked.connect(self.handleDisconnect)

        self.refresh_btn = QPushButton("Refresh port list")
        self.refresh_btn.clicked.connect(self.populatePortList)

        connection_form_layout.addRow(self.connection_label)
        connection_form_layout.addRow("Connection Port:", self.connection_port)
        connection_form_layout.addRow("Baud Rate: ", self.connection_baudrate)
        connection_form_layout.addRow(self.connect_btn)
        connection_form_layout.addRow(self.disconnect_btn)
        connection_form_layout.addRow(self.refresh_btn)

        main_layout.addLayout(connection_form_layout, 1, 6, 5, 6)

        button_layout = QHBoxLayout()
        button_layout.addStretch()
        self.reset_button = QPushButton("Tilbakestill")
        self.reset_button.clicked.connect(self.handleReset)

        self.save_button = QPushButton("Lagre")
        self.save_button.clicked.connect(self.handleSave)

        button_layout.addWidget(self.reset_button)
        button_layout.addWidget(self.save_button)

        main_layout.addLayout(button_layout, 11, 0, 1, 12)
        self.setLayout(main_layout)

        ModBusThread.connection_status.connect(self.updateConnectionLabel)

    def handleSave(self):
        print("Saved!!!")

    def handleReset(self):
        print("Resttting.....!!!")

    def updateConnectionLabel(self, value):
        self.connection_label.setText(f"Connection status: {value}")
        if value:
            self.connection_label.setStyleSheet("QLabel {color:green }")
            self.connected = True
        else:
            self.connection_label.setStyleSheet("QLabel {color:red}")
            self.connected = False

    def populatePortList(self):
        self.connection_port.clear()
        for port in list_ports.comports():
            self.connection_port.addItem(port.device)
        AppLogger.log(f"Populated the port list")

    def handleConnect(self):
        if not ModBusThread.isRunning():
            ModBusThread.setConnection(
                port=self.connection_port.currentText(),
                baudrate=int(self.connection_baudrate.text()),
                running=True,
            )
            ModBusThread.start()

    def handleDisconnect(self):
        if ModBusThread.isRunning():
            ModBusThread.stop()
            AppLogger.log(f"Disconnected from the modbus thread")
        else:
            AppLogger.log(f"No active modebus thread")

    def getSettingsData(self):
        """Returns settings from the settings page"""
        return {
            "p_ledd": self.p_ledd.text(),
            "i_ledd": self.i_ledd.text(),
            "d_ledd": self.d_ledd.text(),
            "connection_port": self.connection_port.currentText(),
            "connection_baudrate": self.connection_baudrate.text(),
        }


if __name__ == "__main__":
    print("This file is not main to be run")
