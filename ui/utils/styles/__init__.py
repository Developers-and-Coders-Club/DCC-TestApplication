"""
DCC Exam UI Styles Package.

Dark theme stylesheet with modular components.
"""

from .colors import COLORS, ACCENT_VARIANTS
from .base import get_complete_stylesheet
from .accent import get_accent_stylesheet, get_available_accents
from .highdpi import setup_high_dpi, apply_stylesheet, get_stylesheet

__all__ = [
    # Colors
    "COLORS",
    "ACCENT_VARIANTS",
    # Stylesheet functions
    "get_complete_stylesheet",
    "get_accent_stylesheet",
    "get_available_accents",
    "get_stylesheet",
    # High DPI
    "setup_high_dpi",
    "apply_stylesheet",
]

__version__ = "1.0.0"