import csv
from datetime import datetime

import pyqtgraph as pg
from PyQt6.QtGui import QFont
from PyQt6.QtWidgets import (
    QFileDialog,
    QHBoxLayout,
    QLabel,
    QMessageBox,
    QPushButton,
    QVBoxLayout,
    QWidget,
)
from pyqtgraph.Qt import QtCore

from tools import MeasurementData


class DistancePage(QWidget):
    def __init__(self, modbus, AppLogger) -> None:
        super().__init__()
        layout = QVBoxLayout()
        top_box = QHBoxLayout()
        title_layout = QVBoxLayout()
        ss_button_layout = QVBoxLayout()
        self.AppLogger = AppLogger
        self.ModBusThread = modbus
        # Title and connection info
        self.title = QLabel("Avstandsmåling og regulering")
        self.title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        self.connection_status = QLabel("Gå til instillinger for å koble til en node")
        self.connection_status.setStyleSheet("QLabel {color:red}")
        self.connection_status.setFont(QFont("Arial", 16, QFont.Weight.Bold))
        self.start_btn = QPushButton("Start motor")
        self.start_btn.clicked.connect(self.handleStart)
        self.stop_btn = QPushButton("Sopp motor")
        self.stop_btn.clicked.connect(self.handleStop)
        self.time = list()
        self.sensor_mm = list()
        self.paadrag = list()
        self.reference = list()
        self.avvik = list()
        self.motor_status = 0
        title_layout.addWidget(self.title)
        title_layout.addWidget(self.connection_status)
        ss_button_layout.addWidget(self.start_btn)
        ss_button_layout.addWidget(self.stop_btn)
        top_box.addLayout(title_layout)
        top_box.addStretch()
        top_box.addLayout(ss_button_layout)
        layout.addLayout(top_box)

        app_bg = self.palette().color(self.backgroundRole())
        graphics = pg.GraphicsLayoutWidget()
        graphics.setBackground(app_bg)
        pg.setConfigOption("foreground", "w")
        plot_widget = pg.PlotWidget()

        # Plot 1
        self.distance_plot = graphics.addPlot(row=0, col=0, title="Avstandsmåling")
        self.distance_plot.addLegend()
        self.distance_plot.showGrid(x=True, y=True)
        self.distance_plot.setLabel("left", "Avstand (mm)")
        self.distance_curve = self.distance_plot.plot(
            [], [], pen=pg.mkPen("g", width=2), name="Avstand"
        )
        self.distance_reference_curve = self.distance_plot.plot(
            [], [], pen=pg.mkPen("r", width=2, style=QtCore.Qt.PenStyle.DotLine), name="Referanse"
        )

        # Plot 2
        self.avvik_plot = graphics.addPlot(row=1, col=0, title="Avvik")
        self.avvik_plot.setXLink(self.distance_plot)
        self.avvik_plot.addLegend()
        self.avvik_plot.showGrid(x=True, y=True)
        self.avvik_plot.setLabel("left", "Avvik (mm)")
        self.avvik_curve = self.avvik_plot.plot(
            [], [], pen=pg.mkPen("g", width=2), name="avvik"
        )

        # Plot 3
        self.accel_plot = graphics.addPlot(row=2, col=0, title="Totalt pådrag")
        self.accel_plot.setXLink(self.distance_plot)
        self.accel_plot.addLegend()
        self.accel_plot.showGrid(x=True, y=True)
        self.accel_plot.setLabel("left", "Pådrag")
        self.accel_plot.setLabel("bottom", "Tid (s)")
        self.accel_curve = self.accel_plot.plot(
            [], [], pen=pg.mkPen("y", width=2), name="Totalt Pådrag"
        )

        layout.addWidget(graphics)

        self.btn_box = QHBoxLayout()
        self.export_btn = QPushButton("Export data")
        self.export_btn.clicked.connect(self.handleExport)
        self.btn_box.addStretch()
        self.btn_box.addWidget(self.export_btn)
        layout.addLayout(self.btn_box)

        self.ModBusThread.data_received.connect(self.update_graph)
        self.ModBusThread.connection_status.connect(self.update_connectionlabel)
        self.setLayout(layout)

    def update_title(self, data):
        self.title.setText(f"info {data}")

    def update_connectionlabel(self, value):
        if value:
            self.connection_status.setText("Koblet til")
            self.connection_status.setStyleSheet("QLabel {color:green}")
        else:
            self.connection_status.setText(
                "Gå til instillinger for å koble til en node"
            )
            self.connection_status.setStyleSheet("QLabel {color:red}")

    def handleStart(self):
        self.ModBusThread.sendMotorStatus(1)
    def handleStop(self):
        self.ModBusThread.sendMotorStatus(0)

    def update_graph(self, data: MeasurementData):
        self.time.append(data.time)
        self.sensor_mm.append(data.sensor_mm)
        self.paadrag.append(data.paadrag)
        self.reference.append(data.referanse)
        self.avvik.append(data.avvik)
        self.motor_status = data.motor_status

        self.distance_curve.setData(self.time, self.sensor_mm)
        self.distance_reference_curve.setData(self.time, self.reference)
        self.avvik_curve.setData(self.time, self.avvik)
        self.accel_curve.setData(self.time, self.paadrag)

        if self.motor_status:
            self.start_btn.setEnabled(False)
            self.stop_btn.setEnabled(True)
        if not self.motor_status:
            self.stop_btn.setEnabled(False)
            self.start_btn.setEnabled(True)


    def handleExport(self):
        if not self.time:
            QMessageBox.information(self, "Eksporter", "Ingen data å eksportere ennå.")
            return

        default_name = f"regulering_{datetime.now():%Y%m%d_%H%M%S}.csv"
        path, _ = QFileDialog.getSaveFileName(
            self, "Eksporter data", default_name, "CSV-filer (*.csv)"
        )
        if not path:          # brukeren avbrøt
            return
        if not path.lower().endswith(".csv"):
            path += ".csv"

        try:
            with open(path, "w", newline="", encoding="utf-8-sig") as f:
                writer = csv.writer(f, delimiter=";")
                writer.writerow(
                    ["Tid (s)", "Avstand (mm)", "Referanse (mm)", "Avvik (mm)", "Paadrag (Hz)"]
                )
                for row in zip(
                    self.time, self.sensor_mm, self.reference, self.avvik, self.paadrag
                ):
                    writer.writerow(row)
            self.AppLogger.info(f"Eksporterte {len(self.time)} rader til {path}")
        except OSError as e:
            QMessageBox.critical(self, "Eksporter", f"Kunne ikke lagre filen:\n{e}")
if __name__ == "__main__":
    print("This file is not main to be run")
