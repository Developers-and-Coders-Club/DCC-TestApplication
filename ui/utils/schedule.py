"""
Schedule utilities for test availability.

Parses and compares ISO-like local datetime strings (YYYY-MM-DDTHH:MM:SS).
Uses Python's standard library only.
"""

from datetime import datetime
from typing import Optional


def parse_available_from(value: str) -> Optional[datetime]:
    """
    Parse an 'available_from' string into a datetime.

    Args:
        value: String in format YYYY-MM-DDTHH:MM:SS (local time, no timezone).
               Empty string means no restriction.

    Returns:
        datetime object in local time, or None if value is empty/falsy.
    """
    if not value:
        return None
    return datetime.fromisoformat(value)


def seconds_until(scheduled: datetime, now: Optional[datetime] = None) -> float:
    """
    Seconds until the scheduled time.

    Args:
        scheduled: Target datetime (naive = local time).
        now: Optional reference time; defaults to datetime.now().

    Returns:
        Positive if scheduled is in the future, negative if past.
    """
    if now is None:
        now = datetime.now()
    return (scheduled - now).total_seconds()


def format_remaining(seconds: float) -> str:
    """
    Format seconds into a human-readable countdown string.

    Examples:
        61         -> "00:01:01"
        3661       -> "01:01:01"
        90061      -> "1d 01:01:01"
    """
    total = int(max(0, seconds))
    days = total // 86400
    hours = (total % 86400) // 3600
    minutes = (total % 3600) // 60
    secs = total % 60

    if days > 0:
        return f"{days}d {hours:02d}:{minutes:02d}:{secs:02d}"
    return f"{hours:02d}:{minutes:02d}:{secs:02d}"


def format_scheduled(scheduled: datetime) -> str:
    """
    Format a scheduled datetime for display.

    Example: "Thursday, 10 December 2026 at 09:00"
    """
    return scheduled.strftime("%A, %d %B %Y at %H:%M")


def is_available(scheduled: Optional[datetime]) -> bool:
    """
    Check if the scheduled time has arrived (or no restriction).

    Args:
        scheduled: Target datetime or None (unrestricted).

    Returns:
        True if available now, False if still in the future.
    """
    if scheduled is None:
        return True
    return seconds_until(scheduled) <= 0