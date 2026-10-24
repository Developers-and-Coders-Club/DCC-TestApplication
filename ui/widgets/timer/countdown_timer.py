"""
Countdown Timer Widget.

Displays a countdown timer in MM:SS format with color-coded warnings.
"""

from PyQt6.QtWidgets import QWidget, QHBoxLayout, QLabel
from PyQt6.QtCore import Qt, QTimer, pyqtSignal
from PyQt6.QtGui import QFont

from ui.utils.styles import COLORS


class CountdownTimer(QWidget):
    """
    Countdown timer widget with MM:SS display.
    
    Features:
    - Configurable duration
    - Color-coded warnings (normal → warning → critical)
    - Pause/resume support
    - time_up signal when timer reaches zero
    """
    
    # Signal emitted when timer reaches zero
    time_up = pyqtSignal()
    
    # Signal emitted on each tick (remaining_seconds)
    tick = pyqtSignal(int)
    
    # Default warning thresholds (in seconds)
    DEFAULT_WARNING_THRESHOLD = 300  # 5 minutes
    DEFAULT_CRITICAL_THRESHOLD = 60  # 1 minute
    
    def __init__(
        self,
        duration_seconds: int = 3600,
        warning_threshold: int = None,
        critical_threshold: int = None,
        parent=None
    ):
        super().__init__(parent)
        self._duration_seconds = duration_seconds
        self._remaining_seconds = duration_seconds
        self._warning_threshold = warning_threshold or self.DEFAULT_WARNING_THRESHOLD
        self._critical_threshold = critical_threshold or self.DEFAULT_CRITICAL_THRESHOLD
        self._running = False
        self._paused = False
        
        self._init_ui()
        self._setup_timer()
    
    def _init_ui(self) -> None:
        """Initialize the UI."""
        layout = QHBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(0)
        
        # Timer label
        self._timer_label = QLabel()
        self._timer_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self._timer_label.setMinimumWidth(100)
        self._timer_label.setStyleSheet(self._get_normal_style())
        
        # Set monospace font
        font = QFont("Monospace", 24, QFont.Weight.Bold)
        self._timer_label.setFont(font)
        
        layout.addWidget(self._timer_label)
        self._update_display()
    
    def _setup_timer(self) -> None:
        """Setup the QTimer."""
        self._timer = QTimer(self)
        self._timer.setInterval(1000)
        self._timer.timeout.connect(self._on_tick)
    
    def _get_normal_style(self) -> str:
        return f"""
            QLabel {{
                color: {COLORS['accent_blue']};
                background-color: {COLORS['bg_tertiary']};
                border-radius: 8px;
                padding: 8px 16px;
            }}
        """
    
    def _get_warning_style(self) -> str:
        return f"""
            QLabel {{
                color: {COLORS['accent_orange']};
                background-color: {COLORS['bg_tertiary']};
                border-radius: 8px;
                padding: 8px 16px;
            }}
        """
    
    def _get_critical_style(self) -> str:
        return f"""
            QLabel {{
                color: {COLORS['accent_red']};
                background-color: {COLORS['bg_tertiary']};
                border-radius: 8px;
                padding: 8px 16px;
            }}
        """
    
    def _update_display(self) -> None:
        """Update the timer display."""
        mins = self._remaining_seconds // 60
        secs = self._remaining_seconds % 60
        self._timer_label.setText(f"{mins:02d}:{secs:02d}")
        
        # Update color based on remaining time
        if self._remaining_seconds <= self._critical_threshold:
            self._timer_label.setStyleSheet(self._get_critical_style())
        elif self._remaining_seconds <= self._warning_threshold:
            self._timer_label.setStyleSheet(self._get_warning_style())
        else:
            self._timer_label.setStyleSheet(self._get_normal_style())
    
    def _on_tick(self) -> None:
        """Handle timer tick."""
        self._remaining_seconds -= 1
        self._update_display()
        self.tick.emit(self._remaining_seconds)
        
        if self._remaining_seconds <= 0:
            self._timer.stop()
            self._running = False
            self.time_up.emit()
    
    # Public API
    
    def start(self) -> None:
        """Start or resume the timer."""
        if not self._running and not self._paused:
            self._remaining_seconds = self._duration_seconds
        self._timer.start()
        self._running = True
        self._paused = False
    
    def pause(self) -> None:
        """Pause the timer."""
        if self._running:
            self._timer.stop()
            self._running = False
            self._paused = True
    
    def resume(self) -> None:
        """Resume the timer from paused state."""
        if self._paused:
            self._timer.start()
            self._running = True
            self._paused = False
    
    def stop(self) -> None:
        """Stop and reset the timer."""
        self._timer.stop()
        self._running = False
        self._paused = False
        self._remaining_seconds = self._duration_seconds
        self._update_display()
    
    def reset(self, duration_seconds: int = None) -> None:
        """Reset timer with optional new duration."""
        if duration_seconds is not None:
            self._duration_seconds = duration_seconds
        self._remaining_seconds = self._duration_seconds
        self._update_display()
        if not self._running:
            self._timer.stop()
            self._running = False
            self._paused = False
    
    def set_duration(self, duration_seconds: int) -> None:
        """Set the timer duration."""
        self._duration_seconds = duration_seconds
        if not self._running:
            self._remaining_seconds = duration_seconds
            self._update_display()
    
    def add_time(self, seconds: int) -> None:
        """Add time to the timer."""
        self._remaining_seconds += seconds
        self._duration_seconds += seconds
        self._update_display()
    
    @property
    def remaining_seconds(self) -> int:
        return self._remaining_seconds
    
    @property
    def duration_seconds(self) -> int:
        return self._duration_seconds
    
    @property
    def is_running(self) -> bool:
        return self._running
    
    @property
    def is_paused(self) -> bool:
        return self._paused
    
    @property
    def progress_percent(self) -> float:
        """Get progress as percentage (0-100)."""
        if self._duration_seconds == 0:
            return 100.0
        return ((self._duration_seconds - self._remaining_seconds) / self._duration_seconds) * 100
    
    def get_formatted_time(self) -> str:
        """Get formatted MM:SS string."""
        mins = self._remaining_seconds // 60
        secs = self._remaining_seconds % 60
        return f"{mins:02d}:{secs:02d}"
    
    def closeEvent(self, event) -> None:
        """Clean up on close."""
        self._timer.stop()
        super().closeEvent(event)