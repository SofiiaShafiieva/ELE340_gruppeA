import pyqtgraph as pg
from PyQt6.QtGui import QFont
from PyQt6.QtWidgets import QLabel, QVBoxLayout, QWidget
from pyqtgraph.Qt import QtCore

from modbus import ModBusThread
from tools import MeasurementData


class DistancePage(QWidget):
    def __init__(self) -> None:
        super().__init__()
        layout = QVBoxLayout()

        # Title and connection info
        self.title = QLabel("Avstandsmåling og regulering")
        self.title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        self.connection_status = QLabel("Gå til instillinger for å koble til en node")
        self.connection_status.setStyleSheet("QLabel {color:red}")
        self.connection_status.setFont(QFont("Arial", 16, QFont.Weight.Bold))
        layout.addWidget(self.title)
        layout.addWidget(self.connection_status)
        self.time = list()
        self.x_cor = list()
        self.y_cor = list()
        self.z_cor = list()
        self.sensor_mm = list()
        self.paadrag = list()
        self.reference = list()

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
        self.speed_plot = graphics.addPlot(row=1, col=0, title="Systemfart")
        self.speed_plot.setXLink(self.distance_plot)
        self.speed_plot.addLegend()
        self.speed_plot.showGrid(x=True, y=True)
        self.speed_plot.setLabel("left", "Fart (mm/s)")
        self.speed_curve = self.speed_plot.plot(
            [], [], pen=pg.mkPen("g", width=2), name="Systemfart"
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

        ModBusThread.data_received.connect(self.update_graph)
        ModBusThread.connection_status.connect(self.update_connectionlabel)
        self.setLayout(layout)

    def update_title(self, data):
        self.title.setText(f"info {data}")

    def update_connectionlabel(self, value):
        if value:
            self.connection_status.setText("Koblet til")
            self.connection_status.setStyleSheet("QLabel {color:green}")
        else:
            self.connection_status = QLabel("Gå til instillinger for å koble til en node")
            self.connection_status.setStyleSheet("QLabel {color:red}")

    def update_graph(self, data: MeasurementData):
        self.time.append(data.time)
        self.sensor_mm.append(data.sensor_mm)
        self.paadrag.append(data.paadrag)
        self.reference.append(data.referanse)

        self.distance_curve.setData(self.time, self.sensor_mm)
        self.distance_reference_curve.setData(self.time, self.reference)
        self.speed_curve.setData(self.time, self.y_cor)
        self.accel_curve.setData(self.time, self.paadrag)


if __name__ == "__main__":
    print("This file is not main to be run")
