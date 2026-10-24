"""
Accent color variants for DCC Exam UI.

Provides alternate accent color stylesheets.
"""

from .colors import COLORS, ACCENT_VARIANTS


def _c(key: str) -> str:
    """Get color value by key."""
    return COLORS.get(key, "")


def get_accent_stylesheet(accent_color: str = "blue") -> str:
    """
    Get a stylesheet with a specific accent color.
    
    Args:
        accent_color: One of "blue", "green", "red", "orange", "purple"
    
    Returns:
        QSS stylesheet string with the specified accent.
    """
    if accent_color not in ACCENT_VARIANTS:
        accent_color = "blue"
    
    primary_key, hover_key, pressed = ACCENT_VARIANTS[accent_color]
    primary = _c(primary_key)
    hover = _c(hover_key)
    
    return f"""
/* ============================================================================
 * Accent Color: {accent_color.capitalize()}
 * ============================================================================ */

QPushButton[primary="true"] {{
    background-color: {primary};
    border-color: {primary};
    color: {_c("text_on_accent")};
}}

QPushButton[primary="true"]:hover {{
    background-color: {hover};
    border-color: {hover};
}}

QPushButton[primary="true"]:pressed {{
    background-color: {pressed};
    border-color: {pressed};
}}

QProgressBar::chunk {{
    background-color: {primary};
}}

QSlider::handle:horizontal {{
    background-color: {primary};
}}

QSlider::handle:horizontal:hover {{
    background-color: {hover};
}}

QSlider::sub-page:horizontal {{
    background-color: {primary};
}}

QCheckBox::indicator:checked {{
    background-color: {primary};
    border-color: {primary};
}}

QRadioButton::indicator:checked::after {{
    background-color: {primary};
}}

QTabBar::tab:selected {{
    border-top-color: {primary};
}}

QMenuBar::item:selected, QMenu::item:selected {{
    background-color: {hover};
}}

QComboBox QAbstractItemView::item:selected {{
    background-color: {primary};
}}

QListView::item:selected, QTreeView::item:selected {{
    background-color: {primary};
}}

QTableView::item:selected {{
    background-color: {primary};
}}

QSplitter::handle:hover {{
    background-color: {primary};
}}
"""


def get_available_accents() -> list:
    """Get list of available accent color names."""
    return list(ACCENT_VARIANTS.keys())