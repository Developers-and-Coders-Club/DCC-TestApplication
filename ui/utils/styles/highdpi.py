"""
High DPI scaling support for DCC Exam UI.
"""

def setup_high_dpi() -> None:
    """
    Configure high DPI scaling for the application.
    
    Should be called before creating QApplication instance.
    """
    from PyQt6.QtCore import Qt
    from PyQt6.QtGui import QGuiApplication
    
    # Enable high DPI scaling (Qt 6 default is enabled)
    # Use PassThrough for fractional scaling support
    QGuiApplication.setHighDpiScaleFactorRoundingPolicy(
        Qt.HighDpiScaleFactorRoundingPolicy.PassThrough
    )
    
    # Note: AA_UseHighDpiPixmaps is Qt 5 only; Qt 6 enables high DPI pixmaps by default


def apply_stylesheet(app, accent: str = "blue") -> None:
    """
    Apply the dark theme stylesheet to a QApplication instance.
    
    Args:
        app: QApplication instance.
        accent: Accent color name ("blue", "green", "red", "orange", "purple").
    """
    from .base import get_complete_stylesheet
    from .accent import get_accent_stylesheet
    
    stylesheet = get_complete_stylesheet() + "\n" + get_accent_stylesheet(accent)
    app.setStyleSheet(stylesheet)


def get_stylesheet(accent: str = "blue") -> str:
    """
    Get the complete stylesheet as a string.
    
    Args:
        accent: Accent color name.
    
    Returns:
        Complete QSS stylesheet string.
    """
    from .base import get_complete_stylesheet
    from .accent import get_accent_stylesheet
    
    return get_complete_stylesheet() + "\n" + get_accent_stylesheet(accent)