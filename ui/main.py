"""
DCC Exam - Main Entry Point.

Application initialization, argument parsing, and main window creation.
"""

import sys
import argparse
import os
from pathlib import Path

from PyQt6.QtWidgets import QApplication
from PyQt6.QtCore import Qt
from PyQt6.QtGui import QIcon

# Local imports
from ui.utils.styles import setup_high_dpi, apply_stylesheet
from ui.utils.config import get_config
from ui.main_window import MainWindow


def parse_arguments() -> argparse.Namespace:
    """Parse command line arguments."""
    parser = argparse.ArgumentParser(
        prog="dcc-exam",
        description="DCC Exam - Offline Test-Taking Application",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
            Examples:
            dcc-exam                                   # Start in student mode with welcome screen
            dcc-exam --test-file exam.yaml            # Start student mode with YAML test
            dcc-exam --test-file exam.enc             # Start student mode with encrypted exam
            dcc-exam --admin                          # Start in admin mode directly
            dcc-exam --admin --input-dir ./submissions --output-dir ./graded
        """
    )
    
    # Mode selection
    parser.add_argument(
        "--admin",
        action="store_true",
        help="Start in admin mode (collation/grading)"
    )
    
    # Student mode options
    parser.add_argument(
        "--test-file", "-t",
        type=Path,
        help="Path to test YAML file or encrypted exam (.enc/.encrypted) (student mode)"
    )
    
    # Admin mode options
    parser.add_argument(
        "--input-dir", "-i",
        type=Path,
        help="Input directory containing .exam files (admin mode)"
    )
    parser.add_argument(
        "--output-dir", "-o",
        type=Path,
        help="Output directory for collated results (admin mode)"
    )
    parser.add_argument(
        "--checkers", "-c",
        type=int,
        default=3,
        help="Number of checkers for distribution (admin mode, default: 3)"
    )
    parser.add_argument(
        "--format", "-f",
        choices=["csv", "html", "pdf", "all"],
        default="all",
        help="Export format for collated results (admin mode, default: all)"
    )
    
    # General options
    parser.add_argument(
        "--offline",
        action="store_true",
        help="Disable network checks for offline development and testing"
    )
    parser.add_argument(
        "--version", "-v",
        action="version",
        version="%(prog)s 1.0.0"
    )
    parser.add_argument(
        "--debug",
        action="store_true",
        help="Enable debug logging"
    )
    
    return parser.parse_args()


def setup_application() -> QApplication:
    """
    Initialize and configure the QApplication.
    
    Returns:
        Configured QApplication instance.
    """
    # Enable high DPI scaling BEFORE creating QApplication
    setup_high_dpi()
    
    # Create application
    app = QApplication(sys.argv)
    app.setApplicationName("DCC Exam")
    app.setApplicationDisplayName("DCC Exam")
    app.setApplicationVersion("1.0.0")
    app.setOrganizationName("DCC Team")
    app.setOrganizationDomain("dcc-exam.local")
    
    # Set application icon (placeholder - replace with actual icon)
    # app.setWindowIcon(QIcon(":/icons/app_icon.png"))
    
    # Apply dark theme stylesheet
    config = get_config()
    accent = "blue"  # Could be configurable in future
    apply_stylesheet(app, accent)
    
    return app


def main() -> int:
    """
    Main application entry point.
    
    Returns:
        Exit code (0 for success, non-zero for error).
    """
    # Parse arguments
    args = parse_arguments()
    if args.offline:
        os.environ["DCC_OFFLINE_MODE"] = "1"
    
    # Setup application
    app = setup_application()
    
    # Get configuration
    cfg = get_config()
    
    # Create and show main window
    window = MainWindow(config=cfg.config)
    
    # Apply command-line arguments
    if args.admin:
        window.set_admin_mode(
            input_dir=args.input_dir,
            output_dir=args.output_dir,
            num_checkers=args.checkers,
            export_format=args.format
        )
    elif args.test_file:
        window.load_test_file(args.test_file)
    
    window.show()
    
    # Run application
    return app.exec()


if __name__ == "__main__":
    sys.exit(main())