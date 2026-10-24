"""
Color palette for DCC Exam UI dark theme.

Centralized color definitions for consistent theming.
"""

# Dark theme color palette
COLORS = {
    # Base colors
    "bg_primary": "#1e1e2e",        # Main background
    "bg_secondary": "#252536",      # Secondary background (cards, panels)
    "bg_tertiary": "#2d2d44",       # Tertiary background (inputs, hover)
    "bg_hover": "#3a3a5c",          # Hover state
    "bg_pressed": "#4a4a7c",        # Pressed/active state
    "bg_focus": "#3a3a5c",          # Focus state
    
    # Text colors
    "text_primary": "#e0e0e0",      # Primary text
    "text_secondary": "#a0a0b0",    # Secondary text (labels, hints)
    "text_muted": "#707080",        # Muted text (disabled, placeholders)
    "text_on_accent": "#ffffff",    # Text on accent background
    
    # Accent colors
    "accent_blue": "#3b82f6",       # Primary accent (buttons, links)
    "accent_blue_hover": "#60a5fa",
    "accent_blue_pressed": "#2563eb",
    "accent_green": "#22c55e",      # Success/online
    "accent_green_hover": "#4ade80",
    "accent_red": "#ef4444",        # Error/offline/danger
    "accent_red_hover": "#f87171",
    "accent_orange": "#f97316",     # Warning
    "accent_orange_hover": "#fb923c",
    "accent_purple": "#a855f7",     # Admin mode
    "accent_purple_hover": "#c084fc",
    
    # Border colors
    "border_subtle": "#3a3a5c",     # Subtle borders
    "border_default": "#4a4a6a",    # Default borders
    "border_focus": "#3b82f6",      # Focus borders
    "border_error": "#ef4444",      # Error borders
    
    # Special
    "overlay_bg": "rgba(30, 30, 46, 0.95)",  # Modal overlay
    "shadow": "rgba(0, 0, 0, 0.3)",           # Shadows
    "selection_bg": "#3b82f6",                # Text selection
    "selection_text": "#ffffff",
}


# Accent color variants for theming
ACCENT_VARIANTS = {
    "blue": ("accent_blue", "accent_blue_hover", "accent_blue_pressed"),
    "green": ("accent_green", "accent_green_hover", "#16a34a"),
    "red": ("accent_red", "accent_red_hover", "#dc2626"),
    "orange": ("accent_orange", "accent_orange_hover", "#ea580c"),
    "purple": ("accent_purple", "accent_purple_hover", "#9333ea"),
}