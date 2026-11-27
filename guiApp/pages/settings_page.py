
from PyQt6.QtGui import QFont
from PyQt6.QtWidgets import (
    QComboBox,
    QFormLayout,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QPushButton,
    QVBoxLayout,
    QWidget,
)
from serial.tools import list_ports

from tools import MeasurementData


class SettingPage(QWidget):
    def __init__(self, modbus, AppLogger) -> None:
        super().__init__()
        main_layout = QGridLayout()
        title = QLabel("System Instillinger")
        title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        main_layout.addWidget(title, 0, 0, 1, 12)
        self.connected = False
        self.ModBusThread = modbus
        self.AppLogger = AppLogger
        # PID
        pid_form_layout = QFormLayout()
        self.pid_label = QLabel("PID - Parameters")
        self.p_ledd = QLineEdit("")
        self.i_ledd = QLineEdit("")
        self.d_ledd = QLineEdit("")
        self.refresh_pid_btn = QPushButton("Hent Ut")
        self.refresh_pid_btn.clicked.connect(self.handlePIDUpdate)
        self.save_pid_btn = QPushButton("Lagre")
        self.save_pid_btn.clicked.connect(self.handlePIDSave)

        # 3. Add rows to the form (Label, Input Widget)
        pid_form_layout.addRow(self.pid_label)
        pid_form_layout.addRow("P:", self.p_ledd)
        pid_form_layout.addRow("I: ", self.i_ledd)
        pid_form_layout.addRow("D: ", self.d_ledd)
        pid_form_layout.addRow(self.refresh_pid_btn)
        pid_form_layout.addRow(self.save_pid_btn)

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

        # main_layout.addLayout(button_layout, 11, 0, 1, 12)

        # Referanse
        
        ref_layout = QVBoxLayout()
        self.referanse_label = QLabel("Referanse (mm)")
        self.referanse_input = QLineEdit()
        self.referanse_input.setFont(QFont("Arial", 24))
        self.referanse_input.setFixedHeight(60)

        self.refresh_ref_btn = QPushButton("Hent Ut")
        self.refresh_ref_btn.clicked.connect(self.handleREFUpdate)
        self.save_ref_btn = QPushButton("Lagre")
        self.save_ref_btn.clicked.connect(self.handleREFSave)

        ref_layout.addWidget(self.referanse_label)
        ref_layout.addWidget(self.referanse_input)
        ref_layout.addWidget(self.refresh_ref_btn)
        ref_layout.addWidget(self.save_ref_btn)

        ref_layout.addStretch()
        main_layout.addLayout(ref_layout, 3, 0, 3, 3)
        self.setLayout(main_layout)

        self.ModBusThread.connection_status.connect(self.updateConnectionLabel)
        self.ModBusThread.data_received.connect(self.updateSettings)

    def handlePIDUpdate(self):
        self.p_ledd.setText(str(self.p))
        self.i_ledd.setText(str(self.i))
        self.d_ledd.setText(str(self.d))

    def handlePIDSave(self):
        p = self.p_ledd.text()
        i = self.i_ledd.text()
        d = self.d_ledd.text()

        p = float(p)
        i = float(i)
        d = float(d)
        self.ModBusThread.sendPID(p,i,d)
        
    def handleREFUpdate(self):
        self.referanse_input.setText(str(self.referanse))
        print("referanse hentet")

    def handleREFSave(self):
        ny_referanse = self.referanse_input.text()

        self.ModBusThread.sendREF(int(ny_referanse))

    def handleSave(self):
        p = self.p_ledd.text()
        i = self.i_ledd.text()
        d = self.d_ledd.text()
        print(f"{p}, {i}, {d}")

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
        self.AppLogger.log("Populated the port list")


    def handleConnect(self):
        if not self.ModBusThread.isRunning():
            self.ModBusThread.setConnection(
                port=self.connection_port.currentText(),
                baudrate=int(self.connection_baudrate.text()),
                running=True,
            )
            self.ModBusThread.start()

    def updateSettings(self, data: MeasurementData):
        pid = data.pid
        self.referanse = data.referanse
        self.p = pid[0]
        self.i = pid[1]
        self.d = pid[2]

    def handleDisconnect(self):
        if self.ModBusThread.isRunning():
            self.ModBusThread.stop()
            self.AppLogger.log("Disconnected from the modbus thread")
        else:
            self.AppLogger.log("No active modebus thread")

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
