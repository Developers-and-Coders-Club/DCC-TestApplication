"""
Tests for schedule utilities.
Run with: PYTHONPATH=. python tests/test_schedule.py
"""

from datetime import datetime, timedelta
import sys
import os

# Add project root to path
sys.path.insert(0, os.path.dirname(os.path.dirname(__file__)))

from ui.utils.schedule import (
    parse_available_from,
    seconds_until,
    format_remaining,
    format_scheduled,
    is_available,
)


def test_parse_empty():
    """Empty string returns None."""
    assert parse_available_from("") is None
    assert parse_available_from(None) is None


def test_parse_valid():
    """Valid ISO-like string parses correctly."""
    dt = parse_available_from("2026-12-10T09:00:00")
    assert dt is not None
    assert dt.year == 2026
    assert dt.month == 12
    assert dt.day == 10
    assert dt.hour == 9
    assert dt.minute == 0
    assert dt.second == 0


def test_seconds_until_future():
    """Future time returns positive seconds."""
    future = datetime.now() + timedelta(hours=1)
    secs = seconds_until(future)
    assert 3500 < secs < 3700  # ~1 hour


def test_seconds_until_past():
    """Past time returns negative seconds."""
    past = datetime.now() - timedelta(hours=1)
    secs = seconds_until(past)
    assert -3700 < secs < -3500


def test_format_remaining():
    """Countdown formatting works."""
    assert format_remaining(0) == "00:00:00"
    assert format_remaining(59) == "00:00:59"
    assert format_remaining(60) == "00:01:00"
    assert format_remaining(3599) == "00:59:59"
    assert format_remaining(3600) == "01:00:00"
    assert format_remaining(3661) == "01:01:01"
    assert format_remaining(86400) == "1d 00:00:00"
    assert format_remaining(90061) == "1d 01:01:01"
    # Negative becomes zero
    assert format_remaining(-10) == "00:00:00"


def test_format_scheduled():
    """Scheduled time formatting for display."""
    dt = datetime(2026, 12, 10, 9, 0, 0)
    formatted = format_scheduled(dt)
    assert "2026" in formatted
    assert "December" in formatted
    assert "10" in formatted
    assert "09:00" in formatted


def test_is_available_no_restriction():
    """None means always available."""
    assert is_available(None) is True


def test_is_available_future():
    """Future time is not available."""
    future = datetime.now() + timedelta(hours=1)
    assert is_available(future) is False


def test_is_available_past():
    """Past time is available."""
    past = datetime.now() - timedelta(hours=1)
    assert is_available(past) is True


def test_is_available_now():
    """Exactly now is available."""
    now = datetime.now()
    assert is_available(now) is True


if __name__ == "__main__":
    test_parse_empty()
    test_parse_valid()
    test_seconds_until_future()
    test_seconds_until_past()
    test_format_remaining()
    test_format_scheduled()
    test_is_available_no_restriction()
    test_is_available_future()
    test_is_available_past()
    test_is_available_now()
    print("All schedule tests passed!")