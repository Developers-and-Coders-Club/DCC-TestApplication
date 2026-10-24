"""
Base stylesheet components for DCC Exam UI.

Modular QSS stylesheet building blocks.
"""

from .colors import COLORS, ACCENT_VARIANTS


def _c(key: str) -> str:
    """Get color value by key."""
    return COLORS.get(key, "")


def get_global_styles() -> str:
    """Global/base widget styles."""
    return f"""
/* ============================================================================
 * Global / Base Widget Styles
 * ============================================================================ */

* {{
    font-family: "Segoe UI", "Ubuntu", "Cantarell", "Noto Sans", sans-serif;
    font-size: 13px;
    color: {_c("text_primary")};
}}

QWidget {{
    background-color: {_c("bg_primary")};
    color: {_c("text_primary")};
    border: none;
}}

/* Scrollbars */
QScrollBar:vertical {{
    background-color: {_c("bg_secondary")};
    width: 10px;
    border: none;
    margin: 0;
}}

QScrollBar::handle:vertical {{
    background-color: {_c("border_default")};
    min-height: 30px;
    border-radius: 5px;
    margin: 2px;
}}

QScrollBar::handle:vertical:hover {{
    background-color: {_c("bg_hover")};
}}

QScrollBar::handle:vertical:pressed {{
    background-color: {_c("bg_pressed")};
}}

QScrollBar::add-line:vertical,
QScrollBar::sub-line:vertical {{
    height: 0;
    background: none;
}}

QScrollBar::add-page:vertical,
QScrollBar::sub-page:vertical {{
    background: none;
}}

QScrollBar:horizontal {{
    background-color: {_c("bg_secondary")};
    height: 10px;
    border: none;
    margin: 0;
}}

QScrollBar::handle:horizontal {{
    background-color: {_c("border_default")};
    min-width: 30px;
    border-radius: 5px;
    margin: 2px;
}}

QScrollBar::handle:horizontal:hover {{
    background-color: {_c("bg_hover")};
}}

QScrollBar::handle:horizontal:pressed {{
    background-color: {_c("bg_pressed")};
}}

QScrollBar::add-line:horizontal,
QScrollBar::sub-line:horizontal {{
    width: 0;
    background: none;
}}
"""


def get_main_window_styles() -> str:
    """Main window styles."""
    return f"""
/* ============================================================================
 * Main Window & Central Widget
 * ============================================================================ */

QMainWindow {{
    background-color: {_c("bg_primary")};
}}

QMainWindow::separator {{
    background-color: {_c("border_subtle")};
    width: 1px;
    height: 1px;
}}
"""


def get_button_styles() -> str:
    """Button styles (primary, danger, success, flat)."""
    return f"""
/* ============================================================================
 * Buttons
 * ============================================================================ */

QPushButton {{
    background-color: {_c("bg_tertiary")};
    color: {_c("text_primary")};
    border: 1px solid {_c("border_default")};
    border-radius: 6px;
    padding: 8px 16px;
    font-weight: 500;
    min-height: 20px;
}}

QPushButton:hover {{
    background-color: {_c("bg_hover")};
    border-color: {_c("accent_blue")};
}}

QPushButton:pressed {{
    background-color: {_c("bg_pressed")};
    border-color: {_c("accent_blue_pressed")};
}}

QPushButton:disabled {{
    background-color: {_c("bg_secondary")};
    color: {_c("text_muted")};
    border-color: {_c("border_subtle")};
}}

QPushButton:focus {{
    border: 2px solid {_c("accent_blue")};
    padding: 7px 15px;
}}

/* Primary Button (Blue Accent) */
QPushButton[primary="true"] {{
    background-color: {_c("accent_blue")};
    border-color: {_c("accent_blue")};
    color: {_c("text_on_accent")};
}}

QPushButton[primary="true"]:hover {{
    background-color: {_c("accent_blue_hover")};
    border-color: {_c("accent_blue_hover")};
}}

QPushButton[primary="true"]:pressed {{
    background-color: {_c("accent_blue_pressed")};
    border-color: {_c("accent_blue_pressed")};
}}

QPushButton[primary="true"]:disabled {{
    background-color: {_c("bg_secondary")};
    border-color: {_c("border_subtle")};
    color: {_c("text_muted")};
}}

/* Danger Button (Red Accent) */
QPushButton[danger="true"] {{
    background-color: {_c("accent_red")};
    border-color: {_c("accent_red")};
    color: {_c("text_on_accent")};
}}

QPushButton[danger="true"]:hover {{
    background-color: {_c("accent_red_hover")};
    border-color: {_c("accent_red_hover")};
}}

QPushButton[danger="true"]:pressed {{
    background-color: #dc2626;
    border-color: #dc2626;
}}

/* Success Button (Green Accent) */
QPushButton[success="true"] {{
    background-color: {_c("accent_green")};
    border-color: {_c("accent_green")};
    color: {_c("text_on_accent")};
}}

QPushButton[success="true"]:hover {{
    background-color: {_c("accent_green_hover")};
    border-color: {_c("accent_green_hover")};
}}

/* Flat/Tool Button */
QPushButton[flat="true"] {{
    background-color: transparent;
    border: none;
    padding: 6px 12px;
}}

QPushButton[flat="true"]:hover {{
    background-color: {_c("bg_hover")};
    border: none;
}}

QPushButton[flat="true"]:pressed {{
    background-color: {_c("bg_pressed")};
}}
"""


def get_input_styles() -> str:
    """Input widget styles (LineEdit, TextEdit, ComboBox, SpinBox)."""
    return f"""
/* ============================================================================
 * Line Edit, Text Edit, Combo Box, Spin Box
 * ============================================================================ */

QLineEdit, QTextEdit, QPlainTextEdit, QComboBox, QSpinBox, QDoubleSpinBox {{
    background-color: {_c("bg_secondary")};
    color: {_c("text_primary")};
    border: 1px solid {_c("border_default")};
    border-radius: 6px;
    padding: 8px 12px;
    selection-background-color: {_c("selection_bg")};
    selection-color: {_c("selection_text")};
}}

QLineEdit:hover, QTextEdit:hover, QPlainTextEdit:hover,
QComboBox:hover, QSpinBox:hover, QDoubleSpinBox:hover {{
    border-color: {_c("border_focus")};
}}

QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus,
QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus {{
    border: 2px solid {_c("accent_blue")};
    padding: 7px 11px;
}}

QLineEdit:disabled, QTextEdit:disabled, QPlainTextEdit:disabled,
QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled {{
    background-color: {_c("bg_primary")};
    color: {_c("text_muted")};
    border-color: {_c("border_subtle")};
}}

QLineEdit[error="true"], QTextEdit[error="true"],
QComboBox[error="true"], QSpinBox[error="true"] {{
    border-color: {_c("accent_red")};
}}

QLineEdit[error="true"]:focus, QTextEdit[error="true"]:focus,
QComboBox[error="true"]:focus, QSpinBox[error="true"]:focus {{
    border-color: {_c("accent_red")};
}}

/* Placeholder text */
QLineEdit::placeholder, QTextEdit::placeholder, QPlainTextEdit::placeholder {{
    color: {_c("text_muted")};
}}

/* ComboBox specific */
QComboBox {{
    padding-right: 30px;
}}

QComboBox::drop-down {{
    border: none;
    width: 24px;
    subcontrol-origin: padding;
    subcontrol-position: top right;
}}

QComboBox::down-arrow {{
    image: none;
    border-left: 5px solid transparent;
    border-right: 5px solid transparent;
    border-top: 6px solid {_c("text_secondary")};
    margin-right: 8px;
}}

QComboBox::down-arrow:disabled {{
    border-top-color: {_c("text_muted")};
}}

QComboBox QAbstractItemView {{
    background-color: {_c("bg_secondary")};
    border: 1px solid {_c("border_default")};
    border-radius: 6px;
    selection-background-color: {_c("accent_blue")};
    selection-color: {_c("text_on_accent")};
    outline: none;
    padding: 4px;
}}

QComboBox QAbstractItemView::item {{
    padding: 8px 12px;
    border-radius: 4px;
}}

QComboBox QAbstractItemView::item:hover {{
    background-color: {_c("bg_hover")};
}}

/* SpinBox specific */
QSpinBox::up-button, QDoubleSpinBox::up-button {{
    subcontrol-origin: border;
    subcontrol-position: top right;
    width: 24px;
    border: none;
    background: transparent;
    border-radius: 0 6px 0 0;
}}

QSpinBox::down-button, QDoubleSpinBox::down-button {{
    subcontrol-origin: border;
    subcontrol-position: bottom right;
    width: 24px;
    border: none;
    background: transparent;
    border-radius: 0 0 6px 0;
}}

QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover,
QSpinBox::down-button:hover, QDoubleSpinBox::down-button:hover {{
    background-color: {_c("bg_hover")};
}}

QSpinBox::up-arrow, QDoubleSpinBox::up-arrow {{
    image: none;
    border-left: 4px solid transparent;
    border-right: 4px solid transparent;
    border-bottom: 5px solid {_c("text_secondary")};
}}

QSpinBox::down-arrow, QDoubleSpinBox::down-arrow {{
    image: none;
    border-left: 4px solid transparent;
    border-right: 4px solid transparent;
    border-top: 5px solid {_c("text_secondary")};
}}
"""


def get_label_styles() -> str:
    """Label styles."""
    return f"""
/* ============================================================================
 * Labels
 * ============================================================================ */

QLabel {{
    color: {_c("text_primary")};
    background-color: transparent;
}}

QLabel[heading="true"] {{
    font-size: 24px;
    font-weight: 600;
    color: {_c("text_primary")};
}}

QLabel[subheading="true"] {{
    font-size: 18px;
    font-weight: 500;
    color: {_c("text_primary")};
}}

QLabel[muted="true"] {{
    color: {_c("text_secondary")};
}}

QLabel[error="true"] {{
    color: {_c("accent_red")};
}}

QLabel[success="true"] {{
    color: {_c("accent_green")};
}}

QLabel[accent="true"] {{
    color: {_c("accent_blue")};
}}
"""


def get_progress_styles() -> str:
    """Progress bar styles."""
    return f"""
/* ============================================================================
 * Progress Bar
 * ============================================================================ */

QProgressBar {{
    background-color: {_c("bg_secondary")};
    border: 1px solid {_c("border_default")};
    border-radius: 6px;
    text-align: center;
    color: {_c("text_primary")};
    font-weight: 500;
    height: 20px;
}}

QProgressBar::chunk {{
    background-color: {_c("accent_blue")};
    border-radius: 5px;
    margin: 1px;
}}

QProgressBar[error="true"]::chunk {{
    background-color: {_c("accent_red")};
}}

QProgressBar[success="true"]::chunk {{
    background-color: {_c("accent_green")};
}}
"""


def get_slider_styles() -> str:
    """Slider styles."""
    return f"""
/* ============================================================================
 * Slider
 * ============================================================================ */

QSlider::groove:horizontal {{
    background-color: {_c("bg_secondary")};
    height: 6px;
    border-radius: 3px;
}}

QSlider::handle:horizontal {{
    background-color: {_c("accent_blue")};
    width: 18px;
    height: 18px;
    border-radius: 9px;
    margin: -6px 0;
}}

QSlider::handle:horizontal:hover {{
    background-color: {_c("accent_blue_hover")};
}}

QSlider::sub-page:horizontal {{
    background-color: {_c("accent_blue")};
    border-radius: 3px;
}}
"""


def get_checkbox_radio_styles() -> str:
    """Checkbox and RadioButton styles."""
    return f"""
/* ============================================================================
 * CheckBox & RadioButton
 * ============================================================================ */

QCheckBox, QRadioButton {{
    spacing: 8px;
    color: {_c("text_primary")};
}}

QCheckBox::indicator, QRadioButton::indicator {{
    width: 18px;
    height: 18px;
    border-radius: 4px;
    border: 2px solid {_c("border_default")};
    background-color: {_c("bg_secondary")};
}}

QRadioButton::indicator {{
    border-radius: 9px;
}}

QCheckBox::indicator:hover, QRadioButton::indicator:hover {{
    border-color: {_c("accent_blue")};
}}

QCheckBox::indicator:checked {{
    background-color: {_c("accent_blue")};
    border-color: {_c("accent_blue")};
    image: url(data:image/svg+xml;base64,PHN2ZyB3aWR0aD0iMTIiIGhlaWdodD0iOSIgdmlld0JveD0iMCAwIDEyIDkiIGZpbGw9Im5vbmUiIHhtbG5zPSJodHRwOi8vd3d3LnczLm9yZy8yMDAwL3N2ZyI+CjxwYXRoIGQ9Ik0xMC41IDFMNC41IDdMMiA0LjUiIHN0cm9rZT0id2hpdGUiIHN0cm9rZS13aWR0aD0iMiIgc3Ryb2tlLWxpbmVjYXA9InJvdW5kIiBzdHJva2UtbGluZWpvaW49InJvdW5kIi8+Cjwvc3ZnPg==);
}}

QRadioButton::indicator:checked {{
    background-color: {_c("bg_secondary")};
    border-color: {_c("accent_blue")};
}}

QRadioButton::indicator:checked::after {{
    content: "";
    display: block;
    width: 8px;
    height: 8px;
    border-radius: 4px;
    background-color: {_c("accent_blue")};
    margin: 3px;
}}

QCheckBox::indicator:disabled, QRadioButton::indicator:disabled {{
    background-color: {_c("bg_primary")};
    border-color: {_c("border_subtle")};
}}

QCheckBox:disabled, QRadioButton:disabled {{
    color: {_c("text_muted")};
}}
"""


def get_groupbox_styles() -> str:
    """GroupBox styles."""
    return f"""
/* ============================================================================
 * Group Box
 * ============================================================================ */

QGroupBox {{
    background-color: {_c("bg_secondary")};
    border: 1px solid {_c("border_subtle")};
    border-radius: 8px;
    margin-top: 16px;
    padding-top: 16px;
    font-weight: 500;
    color: {_c("text_primary")};
}}

QGroupBox::title {{
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 12px;
    top: 0px;
    padding: 0 8px;
    background-color: {_c("bg_secondary")};
    color: {_c("text_secondary")};
    font-size: 12px;
    font-weight: 600;
    text-transform: uppercase;
    letter-spacing: 0.5px;
}}
"""


def get_tab_styles() -> str:
    """TabWidget styles."""
    return f"""
/* ============================================================================
 * Tab Widget
 * ============================================================================ */

QTabWidget::pane {{
    border: 1px solid {_c("border_subtle")};
    border-radius: 6px;
    background-color: {_c("bg_secondary")};
    top: -1px;
}}

QTabBar::tab {{
    background-color: {_c("bg_primary")};
    color: {_c("text_secondary")};
    border: 1px solid {_c("border_subtle")};
    border-bottom: none;
    border-top-left-radius: 6px;
    border-top-right-radius: 6px;
    padding: 10px 20px;
    margin-right: 2px;
    font-weight: 500;
}}

QTabBar::tab:hover {{
    background-color: {_c("bg_tertiary")};
    color: {_c("text_primary")};
}}

QTabBar::tab:selected {{
    background-color: {_c("bg_secondary")};
    color: {_c("text_primary")};
    border-color: {_c("border_default")};
    border-bottom: 1px solid {_c("bg_secondary")};
}}

QTabBar::tab:disabled {{
    color: {_c("text_muted")};
    background-color: {_c("bg_primary")};
}}
"""


def get_view_styles() -> str:
    """List, Tree, Table view styles."""
    return f"""
/* ============================================================================
 * List View, Tree View, Table View
 * ============================================================================ */

QListView, QTreeView, QTableView {{
    background-color: {_c("bg_secondary")};
    border: 1px solid {_c("border_subtle")};
    border-radius: 6px;
    outline: none;
    selection-background-color: {_c("accent_blue")};
    selection-color: {_c("text_on_accent")};
    show-decoration-selected: 1;
}}

QListView::item, QTreeView::item {{
    padding: 8px 12px;
    border-radius: 4px;
}}

QListView::item:hover, QTreeView::item:hover {{
    background-color: {_c("bg_hover")};
}}

QListView::item:selected, QTreeView::item:selected {{
    background-color: {_c("accent_blue")};
    color: {_c("text_on_accent")};
}}

QTableView::item {{
    padding: 8px 12px;
    border-bottom: 1px solid {_c("border_subtle")};
}}

QTableView::item:selected {{
    background-color: {_c("accent_blue")};
    color: {_c("text_on_accent")};
}}

QHeaderView::section {{
    background-color: {_c("bg_tertiary")};
    color: {_c("text_secondary")};
    padding: 8px 12px;
    border: none;
    border-bottom: 1px solid {_c("border_default")};
    border-right: 1px solid {_c("border_subtle")};
    font-weight: 600;
    font-size: 12px;
    text-transform: uppercase;
    letter-spacing: 0.5px;
}}

QHeaderView::section:last {{
    border-right: none;
}}
"""


def get_menu_toolbar_styles() -> str:
    """MenuBar, Menu, ToolBar styles."""
    return f"""
/* ============================================================================
 * Menu Bar, Menu, Tool Bar
 * ============================================================================ */

QMenuBar {{
    background-color: {_c("bg_secondary")};
    color: {_c("text_primary")};
    border-bottom: 1px solid {_c("border_subtle")};
    padding: 4px 8px;
    spacing: 4px;
}}

QMenuBar::item {{
    background-color: transparent;
    padding: 6px 12px;
    border-radius: 4px;
}}

QMenuBar::item:selected {{
    background-color: {_c("bg_hover")};
}}

QMenuBar::item:pressed {{
    background-color: {_c("bg_pressed")};
}}

QMenu {{
    background-color: {_c("bg_secondary")};
    border: 1px solid {_c("border_default")};
    border-radius: 6px;
    padding: 6px;
}}

QMenu::item {{
    padding: 8px 24px 8px 32px;
    border-radius: 4px;
}}

QMenu::item:selected {{
    background-color: {_c("bg_hover")};
}}

QMenu::item:disabled {{
    color: {_c("text_muted")};
}}

QMenu::separator {{
    height: 1px;
    background-color: {_c("border_subtle")};
    margin: 4px 8px;
}}

QMenu::indicator {{
    width: 16px;
    height: 16px;
}}

QToolBar {{
    background-color: {_c("bg_secondary")};
    border: none;
    border-bottom: 1px solid {_c("border_subtle")};
    spacing: 4px;
    padding: 4px 8px;
}}

QToolBar::separator {{
    background-color: {_c("border_subtle")};
    width: 1px;
    margin: 4px 8px;
}}
"""


def get_statusbar_styles() -> str:
    """StatusBar styles."""
    return f"""
/* ============================================================================
 * Status Bar
 * ============================================================================ */

QStatusBar {{
    background-color: {_c("bg_secondary")};
    color: {_c("text_secondary")};
    border-top: 1px solid {_c("border_subtle")};
    padding: 2px 8px;
}}

QStatusBar::item {{
    border: none;
}}
"""


def get_dock_styles() -> str:
    """DockWidget styles."""
    return f"""
/* ============================================================================
 * Dock Widget
 * ============================================================================ */

QDockWidget {{
    background-color: {_c("bg_primary")};
    titlebar-close-icon: url(:/icons/close.png);
    titlebar-normal-icon: url(:/icons/undock.png);
}}

QDockWidget::title {{
    background-color: {_c("bg_secondary")};
    color: {_c("text_secondary")};
    padding: 8px 12px;
    border-bottom: 1px solid {_c("border_subtle")};
    font-weight: 500;
    font-size: 12px;
    text-transform: uppercase;
    letter-spacing: 0.5px;
}}

QDockWidget::close-button, QDockWidget::float-button {{
    background-color: transparent;
    border: none;
    padding: 4px;
    border-radius: 4px;
}}

QDockWidget::close-button:hover, QDockWidget::float-button:hover {{
    background-color: {_c("bg_hover")};
}}
"""


def get_dialog_styles() -> str:
    """Dialog and MessageBox styles."""
    return f"""
/* ============================================================================
 * Dialog & Message Box
 * ============================================================================ */

QDialog {{
    background-color: {_c("bg_primary")};
    border: 1px solid {_c("border_default")};
    border-radius: 8px;
}}

QMessageBox {{
    background-color: {_c("bg_primary")};
}}

QMessageBox QLabel {{
    color: {_c("text_primary")};
    min-width: 300px;
}}

QMessageBox QPushButton {{
    min-width: 80px;
}}
"""


def get_tooltip_styles() -> str:
    """ToolTip styles."""
    return f"""
/* ============================================================================
 * ToolTip
 * ============================================================================ */

QToolTip {{
    background-color: {_c("bg_tertiary")};
    color: {_c("text_primary")};
    border: 1px solid {_c("border_default")};
    border-radius: 4px;
    padding: 6px 10px;
    font-size: 12px;
}}
"""


def get_custom_indicator_styles() -> str:
    """Custom widget indicator styles (network, badges, cards)."""
    return f"""
/* ============================================================================
 * Custom Widget Indicators (Network, Status, etc.)
 * ============================================================================ */

/* Network indicator states */
QLabel[network="online"] {{
    color: {_c("accent_green")};
    font-weight: 600;
}}

QLabel[network="offline"] {{
    color: {_c("accent_red")};
    font-weight: 600;
}}

QLabel[network="checking"] {{
    color: {_c("accent_orange")};
    font-weight: 600;
}}

/* Status badges */
QLabel[badge="true"] {{
    background-color: {_c("bg_tertiary")};
    color: {_c("text_secondary")};
    border-radius: 10px;
    padding: 2px 8px;
    font-size: 11px;
    font-weight: 600;
}}

QLabel[badge="success"] {{
    background-color: rgba(34, 197, 94, 0.2);
    color: {_c("accent_green")};
}}

QLabel[badge="warning"] {{
    background-color: rgba(249, 115, 22, 0.2);
    color: {_c("accent_orange")};
}}

QLabel[badge="error"] {{
    background-color: rgba(239, 68, 68, 0.2);
    color: {_c("accent_red")};
}}

QLabel[badge="info"] {{
    background-color: rgba(59, 130, 246, 0.2);
    color: {_c("accent_blue")};
}}

/* Card / Panel Widget */
QFrame[card="true"], QWidget[card="true"] {{
    background-color: {_c("bg_secondary")};
    border: 1px solid {_c("border_subtle")};
    border-radius: 8px;
}}

QFrame[card="true"]:hover, QWidget[card="true"]:hover {{
    border-color: {_c("border_default")};
}}
"""


def get_splitter_styles() -> str:
    """Splitter styles."""
    return f"""
/* ============================================================================
 * Splitter
 * ============================================================================ */

QSplitter::handle {{
    background-color: {_c("border_subtle")};
}}

QSplitter::handle:horizontal {{
    width: 2px;
}}

QSplitter::handle:vertical {{
    height: 2px;
}}

QSplitter::handle:hover {{
    background-color: {_c("accent_blue")};
}}
"""


def get_complete_stylesheet() -> str:
    """
    Get the complete assembled stylesheet.
    
    Returns:
        Complete QSS stylesheet string.
    """
    parts = [
        get_global_styles(),
        get_main_window_styles(),
        get_button_styles(),
        get_input_styles(),
        get_label_styles(),
        get_progress_styles(),
        get_slider_styles(),
        get_checkbox_radio_styles(),
        get_groupbox_styles(),
        get_tab_styles(),
        get_view_styles(),
        get_menu_toolbar_styles(),
        get_statusbar_styles(),
        get_dock_styles(),
        get_dialog_styles(),
        get_tooltip_styles(),
        get_custom_indicator_styles(),
        get_splitter_styles(),
    ]
    return "\n".join(parts)