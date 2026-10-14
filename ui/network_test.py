#!/usr/bin/env python3
"""
Minimal UI to test NetworkMonitor integration from dcc_core.
Shows real-time network status with visual indicator.
"""
import sys
import time
from pathlib import Path

# Add build directory to path for dcc_core
BUILD_DIR = Path(__file__).parent.parent / "build"
sys.path.insert(0, str(BUILD_DIR))

try:
    from PyQt6.QtWidgets import (
        QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
        QLabel, QPushButton, QTextEdit, QProgressBar, QFrame
    )
    from PyQt6.QtCore import QTimer, Qt, pyqtSignal, QObject
    from PyQt6.QtGui import QFont, QColor, QPalette
except ImportError as e:
    print(f"PyQt6 not available: {e}")
    print("Install with: pip install PyQt6")
    sys.exit(1)

try:
    import dcc_core
except ImportError as e:
    print(f"dcc_core not available: {e}")
    print("Build the project first: cmake --build build")
    sys.exit(1)


class NetworkStatusWidget(QFrame):
    """Visual indicator for network status."""
    
    def __init__(self, parent=None):
        super().__init__(parent)
        self.setFixedSize(120, 120)
        self.setFrameStyle(QFrame.Shape.Box | QFrame.Shadow.Raised)
        self._is_online = False
        self._setup_ui()
    
    def _setup_ui(self):
        layout = QVBoxLayout(self)
        layout.setAlignment(Qt.AlignmentFlag.AlignCenter)
        
        self.indicator = QLabel("●")
        self.indicator.setAlignment(Qt.AlignmentFlag.AlignCenter)
        font = QFont()
        font.setPointSize(48)
        self.indicator.setFont(font)
        layout.addWidget(self.indicator)
        
        self.label = QLabel("OFFLINE")
        self.label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        font = QFont()
        font.setPointSize(14)
        font.setBold(True)
        self.label.setFont(font)
        layout.addWidget(self.label)
        
        self.set_offline()
    
    def set_online(self):
        self._is_online = True
        self.indicator.setStyleSheet("color: #27ae60;")  # Green
        self.label.setText("ONLINE")
        self.label.setStyleSheet("color: #27ae60; font-weight: bold;")
        self.setStyleSheet("QFrame { border: 3px solid #27ae60; border-radius: 10px; }")
    
    def set_offline(self):
        self._is_online = False
        self.indicator.setStyleSheet("color: #c0392b;")  # Red
        self.label.setText("OFFLINE")
        self.label.setStyleSheet("color: #c0392b; font-weight: bold;")
        self.setStyleSheet("QFrame { border: 3px solid #c0392b; border-radius: 10px; }")


class NetworkMonitorWorker(QObject):
    """Worker to run NetworkMonitor in a way compatible with Qt event loop."""
    status_changed = pyqtSignal(bool)
    log_message = pyqtSignal(str)
    
    def __init__(self):
        super().__init__()
        self.monitor = dcc_core.NetworkMonitor()
        self._running = False
    
    def start(self, interval_ms=1000):
        self._running = True
        self.monitor.start(interval_ms, self._on_network_change)
        self.log_message.emit(f"Network monitor started (interval: {interval_ms}ms)")
    
    def stop(self):
        self._running = False
        self.monitor.stop()
        self.log_message.emit("Network monitor stopped")
    
    def _on_network_change(self, is_online: bool):
        if self._running:
            self.status_changed.emit(is_online)
            status = "ONLINE" if is_online else "OFFLINE"
            self.log_message.emit(f"Network status changed: {status} (at {time.strftime('%H:%M:%S')})")


class NetworkTestWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("DCC Network Monitor Test")
        self.resize(500, 400)
        self.worker = None
        self._setup_ui()
        self._start_monitor()
    
    def _setup_ui(self):
        central = QWidget()
        self.setCentralWidget(central)
        layout = QVBoxLayout(central)
        layout.setSpacing(15)
        layout.setContentsMargins(20, 20, 20, 20)
        
        # Title
        title = QLabel("Network Monitor Integration Test")
        title.setAlignment(Qt.AlignmentFlag.AlignCenter)
        font = QFont()
        font.setPointSize(18)
        font.setBold(True)
        title.setFont(font)
        layout.addWidget(title)
        
        # Status widget
        self.status_widget = NetworkStatusWidget()
        status_layout = QHBoxLayout()
        status_layout.addStretch()
        status_layout.addWidget(self.status_widget)
        status_layout.addStretch()
        layout.addLayout(status_layout)
        
        # Info label
        self.info_label = QLabel("Monitoring network interfaces...")
        self.info_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self.info_label.setStyleSheet("color: #7f8c8d; font-size: 12px;")
        layout.addWidget(self.info_label)
        
        # Progress bar (shows polling activity)
        self.progress = QProgressBar()
        self.progress.setRange(0, 0)  # Indeterminate
        self.progress.setTextVisible(False)
        self.progress.setFixedHeight(6)
        self.progress.setStyleSheet("""
            QProgressBar {
                border: none;
                background: #ecf0f1;
                border-radius: 3px;
            }
            QProgressBar::chunk {
                background: #3498db;
                border-radius: 3px;
            }
        """)
        layout.addWidget(self.progress)
        
        # Log area
        log_label = QLabel("Event Log:")
        log_label.setStyleSheet("font-weight: bold;")
        layout.addWidget(log_label)
        
        self.log_area = QTextEdit()
        self.log_area.setReadOnly(True)
        self.log_area.setMaximumHeight(150)
        self.log_area.setStyleSheet("""
            QTextEdit {
                background: #2c3e50;
                color: #ecf0f1;
                border: 1px solid #34495e;
                border-radius: 5px;
                font-family: 'Monospace', 'Consolas', monospace;
                font-size: 11px;
            }
        """)
        layout.addWidget(self.log_area)
        
        # Control buttons
        button_layout = QHBoxLayout()
        
        self.btn_start = QPushButton("Start Monitoring")
        self.btn_start.clicked.connect(self._start_monitor)
        self.btn_start.setStyleSheet(self._button_style("#27ae60"))
        button_layout.addWidget(self.btn_start)
        
        self.btn_stop = QPushButton("Stop Monitoring")
        self.btn_stop.clicked.connect(self._stop_monitor)
        self.btn_stop.setStyleSheet(self._button_style("#c0392b"))
        button_layout.addWidget(self.btn_stop)
        
        self.btn_check_once = QPushButton("Check Once")
        self.btn_check_once.clicked.connect(self._check_once)
        self.btn_check_once.setStyleSheet(self._button_style("#3498db"))
        button_layout.addWidget(self.btn_check_once)
        
        layout.addLayout(button_layout)
        
        # Status bar
        self.statusBar().showMessage("Ready")
    
    def _button_style(self, color):
        return f"""
            QPushButton {{
                background: {color};
                color: white;
                border: none;
                padding: 10px 20px;
                border-radius: 5px;
                font-weight: bold;
            }}
            QPushButton:hover {{
                background: {color}dd;
            }}
            QPushButton:pressed {{
                background: {color}aa;
            }}
            QPushButton:disabled {{
                background: #95a5a6;
            }}
        """
    
    def _start_monitor(self):
        if self.worker is not None:
            return
        
        self.worker = NetworkMonitorWorker()
        self.worker.status_changed.connect(self._on_status_changed)
        self.worker.log_message.connect(self._log)
        self.worker.start(1000)  # 1 second interval
        
        self.btn_start.setEnabled(False)
        self.btn_stop.setEnabled(True)
        self.statusBar().showMessage("Monitoring active...")
    
    def _stop_monitor(self):
        if self.worker is None:
            return
        
        self.worker.stop()
        self.worker = None
        
        self.btn_start.setEnabled(True)
        self.btn_stop.setEnabled(False)
        self.statusBar().showMessage("Monitoring stopped")
    
    def _check_once(self):
        # Quick one-time check
        monitor = dcc_core.NetworkMonitor()
        is_online = monitor.is_online()
        self._on_status_changed(is_online)
        self._log(f"Manual check: {'ONLINE' if is_online else 'OFFLINE'}")
    
    def _on_status_changed(self, is_online: bool):
        if is_online:
            self.status_widget.set_online()
            self.info_label.setText("Network connection detected")
            self.info_label.setStyleSheet("color: #27ae60; font-size: 12px;")
        else:
            self.status_widget.set_offline()
            self.info_label.setText("No active network connection")
            self.info_label.setStyleSheet("color: #c0392b; font-size: 12px;")
    
    def _log(self, message: str):
        timestamp = time.strftime("%H:%M:%S")
        self.log_area.append(f"[{timestamp}] {message}")
        # Auto-scroll
        scrollbar = self.log_area.verticalScrollBar()
        scrollbar.setValue(scrollbar.maximum())
    
    def closeEvent(self, event):
        self._stop_monitor()
        event.accept()


def main():
    app = QApplication(sys.argv)
    app.setStyle("Fusion")  # Consistent cross-platform look
    
    # Dark theme palette
    palette = QPalette()
    palette.setColor(QPalette.ColorRole.Window, QColor(0x2c, 0x3e, 0x50))
    palette.setColor(QPalette.ColorRole.WindowText, QColor(0xec, 0xf0, 0xf1))
    palette.setColor(QPalette.ColorRole.Base, QColor(0x34, 0x49, 0x5e))
    palette.setColor(QPalette.ColorRole.AlternateBase, QColor(0x2c, 0x3e, 0x50))
    palette.setColor(QPalette.ColorRole.ToolTipBase, QColor(0xec, 0xf0, 0xf1))
    palette.setColor(QPalette.ColorRole.ToolTipText, QColor(0xec, 0xf0, 0xf1))
    palette.setColor(QPalette.ColorRole.Text, QColor(0xec, 0xf0, 0xf1))
    palette.setColor(QPalette.ColorRole.Button, QColor(0x34, 0x49, 0x5e))
    palette.setColor(QPalette.ColorRole.ButtonText, QColor(0xec, 0xf0, 0xf1))
    palette.setColor(QPalette.ColorRole.BrightText, QColor(0xff, 0x00, 0x00))
    palette.setColor(QPalette.ColorRole.Link, QColor(0x34, 0x98, 0xdb))
    palette.setColor(QPalette.ColorRole.Highlight, QColor(0x34, 0x98, 0xdb))
    palette.setColor(QPalette.ColorRole.HighlightedText, QColor(0xec, 0xf0, 0xf1))
    app.setPalette(palette)
    
    window = NetworkTestWindow()
    window.show()
    
    sys.exit(app.exec())


if __name__ == "__main__":
    main()