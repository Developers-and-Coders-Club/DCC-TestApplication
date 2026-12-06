"""
Network Indicator Widget.

Displays real-time network status (online/offline) using dcc_core.NetworkMonitor.
Emits signals for exam lock/unlock logic.
"""

import time

from PyQt6.QtWidgets import QWidget, QHBoxLayout, QLabel
from PyQt6.QtCore import Qt, QTimer, pyqtSignal, QObject
from PyQt6.QtGui import QIcon, QPixmap, QPainter, QColor

try:
    import dcc_core
    DCC_CORE_AVAILABLE = True
except ImportError:
    DCC_CORE_AVAILABLE = False
    dcc_core = None


class NetworkMonitorWrapper(QObject):
    """
    Wrapper around dcc_core.NetworkMonitor for Qt signal integration.
    
    Polls the C++ network monitor and emits Qt signals on state changes.
    """
    
    # Signals
    status_changed = pyqtSignal(bool, str)  # is_online, message
    error_occurred = pyqtSignal(str)
    
    def __init__(self, poll_interval_ms: int = 2000):
        super().__init__()
        self._poll_interval_ms = poll_interval_ms
        self._monitor = None
        self._timer = QTimer()
        self._timer.setInterval(poll_interval_ms)
        self._timer.timeout.connect(self._poll)
        self._last_state = None
        self._initialized = False
    
    def start(self) -> bool:
        """Start network monitoring."""
        if not DCC_CORE_AVAILABLE:
            self.error_occurred.emit("dcc_core module not available")
            return False
        
        try:
            self._monitor = dcc_core.NetworkMonitor()
            # Start with callback (we'll use polling instead for simplicity)
            self._monitor.start(self._poll_interval_ms, lambda online: None)
            self._timer.start()
            self._initialized = True
            
            # Initial poll
            self._poll()
            return True
        except Exception as e:
            self.error_occurred.emit(f"Failed to start network monitor: {e}")
            return False
    
    def stop(self) -> None:
        """Stop network monitoring."""
        self._timer.stop()
        if self._monitor:
            try:
                self._monitor.stop()
            except Exception:
                pass
            self._monitor = None
        self._initialized = False
    
    def _poll(self) -> None:
        """Poll network status and emit signal if changed."""
        if not self._monitor:
            return
        
        try:
            is_online = self._monitor.is_online()
            
            if is_online != self._last_state:
                self._last_state = is_online
                message = "Online" if is_online else "Offline"
                status = "ON" if is_online else "OFF"
                print(f"[{time.strftime('%H:%M:%S')}] Network: {status}", flush=True)
                self.status_changed.emit(is_online, message)
        except Exception as e:
            self.error_occurred.emit(f"Network poll error: {e}")
    
    def is_online(self) -> bool:
        """Get current network status."""
        if self._monitor:
            try:
                return self._monitor.is_online()
            except Exception:
                return False
        return False
    
    @property
    def initialized(self) -> bool:
        return self._initialized


class NetworkIndicator(QWidget):
    """
    Compact network status indicator widget.
    
    Shows a colored dot + text: "● Online" (green) or "● Offline" (red).
    Can be used in status bars, toolbars, or as standalone widget.
    """
    
    # Custom property values for styling
    STATUS_ONLINE = "online"
    STATUS_OFFLINE = "offline"
    STATUS_CHECKING = "checking"
    STATUS_UNAVAILABLE = "unavailable"
    
    def __init__(self, parent=None, poll_interval_ms: int = 2000, show_text: bool = True):
        super().__init__(parent)
        self._show_text = show_text
        self._current_status = self.STATUS_CHECKING
        self._monitor_wrapper = NetworkMonitorWrapper(poll_interval_ms)
        
        self._setup_ui()
        self._connect_signals()
    
    def _setup_ui(self) -> None:
        """Set up the widget UI."""
        layout = QHBoxLayout(self)
        layout.setContentsMargins(4, 2, 4, 2)
        layout.setSpacing(6)
        
        # Status dot (colored circle)
        self._dot_label = QLabel()
        self._dot_label.setFixedSize(10, 10)
        self._dot_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        
        # Status text
        self._text_label = QLabel("Checking...")
        self._text_label.setProperty("network", self.STATUS_CHECKING)
        self._text_label.setMinimumWidth(80)
        
        layout.addWidget(self._dot_label)
        if self._show_text:
            layout.addWidget(self._text_label)
        
        self.setLayout(layout)
        self._update_appearance()
    
    def _connect_signals(self) -> None:
        """Connect monitor signals to UI updates."""
        self._monitor_wrapper.status_changed.connect(self._on_status_changed)
        self._monitor_wrapper.error_occurred.connect(self._on_error)
    
    def _on_status_changed(self, is_online: bool, message: str) -> None:
        """Handle network status change."""
        self._current_status = self.STATUS_ONLINE if is_online else self.STATUS_OFFLINE
        self._text_label.setText(message)
        self._text_label.setProperty("network", self._current_status)
        self._dot_label.setProperty("network", self._current_status)
        self._update_appearance()
    
    def _on_error(self, error_msg: str) -> None:
        """Handle monitor error."""
        self._current_status = self.STATUS_UNAVAILABLE
        self._text_label.setText("Unavailable")
        self._text_label.setProperty("network", self.STATUS_UNAVAILABLE)
        self._dot_label.setProperty("network", self.STATUS_UNAVAILABLE)
        self._update_appearance()
    
    def _update_appearance(self) -> None:
        """Update visual appearance based on current status."""
        # Force style refresh
        self._dot_label.style().unpolish(self._dot_label)
        self._dot_label.style().polish(self._dot_label)
        self._text_label.style().unpolish(self._text_label)
        self._text_label.style().polish(self._text_label)
        
        # Update dot color via stylesheet
        colors = {
            self.STATUS_ONLINE: "#22c55e",      # Green
            self.STATUS_OFFLINE: "#ef4444",     # Red
            self.STATUS_CHECKING: "#f97316",    # Orange
            self.STATUS_UNAVAILABLE: "#707080", # Muted
        }
        color = colors.get(self._current_status, colors[self.STATUS_UNAVAILABLE])
        self._dot_label.setStyleSheet(f"""
            QLabel {{
                background-color: {color};
                border-radius: 5px;
            }}
        """)
    
    def start_monitoring(self) -> bool:
        """Start network monitoring."""
        return self._monitor_wrapper.start()
    
    def stop_monitoring(self) -> None:
        """Stop network monitoring."""
        self._monitor_wrapper.stop()
    
    def is_online(self) -> bool:
        """Check if currently online."""
        return self._monitor_wrapper.is_online()
    
    @property
    def current_status(self) -> str:
        return self._current_status
    
    def set_show_text(self, show: bool) -> None:
        """Show/hide status text."""
        self._show_text = show
        self._text_label.setVisible(show)
    
    def closeEvent(self, event) -> None:
        """Clean up on close."""
        self.stop_monitoring()
        super().closeEvent(event)


class NetworkStatusLabel(QLabel):
    """
    Simple label-only network status for compact spaces.
    
    Shows only text with color coding via [network] property.
    """
    
    def __init__(self, parent=None):
        super().__init__(parent)
        self._monitor_wrapper = NetworkMonitorWrapper()
        self._monitor_wrapper.status_changed.connect(self._on_status_changed)
        self._monitor_wrapper.error_occurred.connect(self._on_error)
        self.setProperty("network", "checking")
        self.setText("Checking...")
    
    def _on_status_changed(self, is_online: bool, message: str) -> None:
        self.setText(message)
        self.setProperty("network", "online" if is_online else "offline")
        self.style().unpolish(self)
        self.style().polish(self)
    
    def _on_error(self, error_msg: str) -> None:
        self.setText("Unavailable")
        self.setProperty("network", "unavailable")
        self.style().unpolish(self)
        self.style().polish(self)
    
    def start_monitoring(self) -> bool:
        return self._monitor_wrapper.start()
    
    def stop_monitoring(self) -> None:
        self._monitor_wrapper.stop()
    
    def is_online(self) -> bool:
        return self._monitor_wrapper.is_online()
    
    def closeEvent(self, event) -> None:
        self.stop_monitoring()
        super().closeEvent(event)


# Convenience function for creating indicator with default settings
def create_network_indicator(parent=None, show_text: bool = True) -> NetworkIndicator:
    """Create a network indicator with default poll interval (2000ms)."""
    indicator = NetworkIndicator(parent, poll_interval_ms=2000, show_text=show_text)
    return indicator


def create_network_status_label(parent=None) -> NetworkStatusLabel:
    """Create a compact label-only network status."""
    return NetworkStatusLabel(parent)