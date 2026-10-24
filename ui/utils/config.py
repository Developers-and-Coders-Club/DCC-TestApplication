"""
Configuration management for DCC Exam UI.

Handles application settings, paths, and user preferences.
"""

import os
import json
from pathlib import Path
from typing import Any, Optional
from dataclasses import dataclass, asdict


@dataclass
class AppConfig:
    """Application configuration data class."""
    # Window settings
    window_width: int = 1200
    window_height: int = 800
    window_maximized: bool = False
    
    # Theme settings
    theme: str = "dark"  # "dark" or "light"
    
    # Paths
    last_test_file: str = ""
    last_export_dir: str = ""
    last_admin_input_dir: str = ""
    last_admin_output_dir: str = ""
    
    # Exam settings
    auto_save_interval_seconds: int = 30
    confirm_before_submit: bool = True
    
    # Admin settings
    default_checker_count: int = 3
    default_export_format: str = "all"  # "csv", "html", "pdf", "all"
    
    # Network monitor
    network_poll_interval_ms: int = 2000


class ConfigManager:
    """Manages application configuration persistence."""
    
    CONFIG_DIR_NAME = "dcc_exam"
    CONFIG_FILE_NAME = "config.json"
    
    def __init__(self):
        self._config_dir = self._get_config_dir()
        self._config_file = self._config_dir / self.CONFIG_FILE_NAME
        self._config = AppConfig()
        self.load()
    
    def _get_config_dir(self) -> Path:
        """Get platform-appropriate config directory."""
        if os.name == "nt":  # Windows
            base = Path(os.environ.get("APPDATA", Path.home() / "AppData" / "Roaming"))
        elif os.name == "posix" and "darwin" in os.uname().sysname.lower():  # macOS
            base = Path.home() / "Library" / "Application Support"
        else:  # Linux/Unix
            base = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
        
        config_dir = base / self.CONFIG_DIR_NAME
        config_dir.mkdir(parents=True, exist_ok=True)
        return config_dir
    
    def load(self) -> None:
        """Load configuration from file."""
        if self._config_file.exists():
            try:
                with open(self._config_file, "r", encoding="utf-8") as f:
                    data = json.load(f)
                # Update only known fields to handle version migrations gracefully
                for key, value in data.items():
                    if hasattr(self._config, key):
                        setattr(self._config, key, value)
            except (json.JSONDecodeError, OSError):
                # If config is corrupted, use defaults
                pass
    
    def save(self) -> None:
        """Save configuration to file."""
        try:
            with open(self._config_file, "w", encoding="utf-8") as f:
                json.dump(asdict(self._config), f, indent=2)
        except OSError:
            # Fail silently - config is not critical
            pass
    
    def get(self, key: str, default: Any = None) -> Any:
        """Get a configuration value."""
        return getattr(self._config, key, default)
    
    def set(self, key: str, value: Any) -> None:
        """Set a configuration value and save."""
        if hasattr(self._config, key):
            setattr(self._config, key, value)
            self.save()
    
    @property
    def config(self) -> AppConfig:
        """Get the full configuration object."""
        return self._config
    
    @property
    def config_dir(self) -> Path:
        """Get the configuration directory path."""
        return self._config_dir


# Global config manager instance
_config_manager: Optional[ConfigManager] = None


def get_config() -> ConfigManager:
    """Get the global configuration manager instance."""
    global _config_manager
    if _config_manager is None:
        _config_manager = ConfigManager()
    return _config_manager