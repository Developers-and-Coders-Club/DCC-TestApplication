"""
Question Widgets for Student Exam View.

Base class and implementations for different question types.
"""

from PyQt6.QtWidgets import (
    QWidget, QVBoxLayout, QHBoxLayout, QLabel, QRadioButton, QButtonGroup,
    QLineEdit, QTextEdit, QScrollArea, QFrame
)
from PyQt6.QtCore import Qt, pyqtSignal
from PyQt6.QtGui import QFont


class QuestionWidget(QWidget):
    """Base class for all question widgets."""
    
    # Signal emitted when answer changes
    answer_changed = pyqtSignal(str, object)  # question_id, answer
    
    def __init__(self, question_data: dict, parent=None):
        super().__init__(parent)
        self._question_data = question_data
        self._question_id = question_data.get("id", "")
        self._question_type = question_data.get("type", "")
        self._prompt = question_data.get("prompt", "")
        self._points = question_data.get("points", 1)
        raw_max = question_data.get("max_length")
        self._max_chars = min(raw_max if raw_max is not None else 2000, 2000)
        self._init_ui()
    
    def _init_ui(self) -> None:
        """Initialize the UI - to be overridden by subclasses."""
        pass
    
    def get_answer(self) -> object:
        """Get the current answer - to be overridden."""
        return None
    
    def set_answer(self, answer: object) -> None:
        """Set the answer - to be overridden."""
        pass
    
    def is_answered(self) -> bool:
        """Check if question has been answered."""
        answer = self.get_answer()
        if answer is None:
            return False
        if isinstance(answer, str):
            return answer.strip() != ""
        return True
    
    @property
    def question_id(self) -> str:
        return self._question_id
    
    @property
    def question_type(self) -> str:
        return self._question_type
    
    @property
    def points(self) -> int:
        return self._points


class MCQWidget(QuestionWidget):
    """Multiple Choice Question widget with radio buttons."""
    
    def __init__(self, question_data: dict, parent=None):
        self._options = question_data.get("options", [])
        self._answer_key = question_data.get("answer_key", "")
        self._radio_buttons = []
        self._button_group = QButtonGroup()
        super().__init__(question_data, parent)
        self._button_group.idClicked.connect(self._on_option_selected)
    
    def _init_ui(self) -> None:
        layout = QVBoxLayout(self)
        layout.setSpacing(12)
        layout.setContentsMargins(16, 16, 16, 16)
        
        # Question header with points
        header_layout = QHBoxLayout()
        
        # Question number and prompt
        prompt_label = QLabel(self._prompt)
        prompt_label.setWordWrap(True)
        prompt_label.setProperty("heading", False)
        prompt_label.setStyleSheet("font-size: 14px; font-weight: 500;")
        header_layout.addWidget(prompt_label, 1)
        
        # Points badge
        points_label = QLabel(f"{self._points} pt{'s' if self._points != 1 else ''}")
        points_label.setProperty("badge", True)
        points_label.setProperty("info", True)
        points_label.setAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignTop)
        header_layout.addWidget(points_label)
        
        layout.addLayout(header_layout)
        
        # Options as radio buttons
        for idx, option in enumerate(self._options):
            option_id = option.get("id", f"opt_{idx}")
            option_text = option.get("text", "")
            
            radio = QRadioButton(f"{option_id}. {option_text}")
            radio.setProperty("option_id", option_id)
            radio.setStyleSheet("""
                QRadioButton {
                    font-size: 13px;
                    padding: 8px 4px;
                    spacing: 10px;
                }
                QRadioButton::indicator {
                    width: 20px;
                    height: 20px;
                }
            """)
            self._button_group.addButton(radio, idx)
            self._radio_buttons.append(radio)
            layout.addWidget(radio)
        
        # Add stretch to push options up
        layout.addStretch()
    
    def _on_option_selected(self, button_id: int) -> None:
        """Handle radio button selection."""
        if 0 <= button_id < len(self._radio_buttons):
            radio = self._radio_buttons[button_id]
            option_id = radio.property("option_id")
            self.answer_changed.emit(self._question_id, option_id)
    
    def get_answer(self) -> str:
        """Get selected option ID."""
        checked_button = self._button_group.checkedButton()
        if checked_button:
            return checked_button.property("option_id")
        return ""
    
    def set_answer(self, answer: str) -> None:
        """Set answer by option ID."""
        for i, radio in enumerate(self._radio_buttons):
            if radio.property("option_id") == answer:
                radio.setChecked(True)
                break
    
    def is_correct(self) -> bool:
        """Check if selected answer is correct."""
        return self.get_answer() == self._answer_key


class FillBlankWidget(QuestionWidget):
    """Fill in the blank question widget."""
    
    def __init__(self, question_data: dict, parent=None):
        super().__init__(question_data, parent)
        self._answer_key = question_data.get("answer_key", "")
        self._case_sensitive = question_data.get("case_sensitive", False)
    
    def _init_ui(self) -> None:
        layout = QVBoxLayout(self)
        layout.setSpacing(12)
        layout.setContentsMargins(16, 16, 16, 16)
        
        # Question header
        header_layout = QHBoxLayout()
        
        prompt_label = QLabel(self._prompt)
        prompt_label.setWordWrap(True)
        prompt_label.setStyleSheet("font-size: 14px; font-weight: 500;")
        header_layout.addWidget(prompt_label, 1)
        
        points_label = QLabel(f"{self._points} pt{'s' if self._points != 1 else ''}")
        points_label.setProperty("badge", True)
        points_label.setProperty("info", True)
        header_layout.addWidget(points_label)
        
        layout.addLayout(header_layout)
        
        # Answer input
        self._answer_input = QLineEdit()
        self._answer_input.setPlaceholderText("Type your answer here...")
        self._answer_input.setMinimumHeight(44)
        self._answer_input.setStyleSheet("font-size: 14px; padding: 10px;")
        self._answer_input.textChanged.connect(self._on_text_changed)
        layout.addWidget(self._answer_input)
        
        layout.addStretch()
    
    def _on_text_changed(self, text: str) -> None:
        self.answer_changed.emit(self._question_id, text.strip())
    
    def get_answer(self) -> str:
        return self._answer_input.text().strip()
    
    def set_answer(self, answer: str) -> None:
        self._answer_input.setText(answer)
    
    def is_correct(self) -> bool:
        answer = self.get_answer()
        if not self._case_sensitive:
            return answer.lower() == self._answer_key.lower()
        return answer == self._answer_key


class ShortAnswerWidget(QuestionWidget):
    """Short answer / essay question widget."""
    
    def __init__(self, question_data: dict, parent=None):
        self._answer_key = question_data.get("answer_key", "")  # Reference answer for grading
        super().__init__(question_data, parent)
    
    def _init_ui(self) -> None:
        layout = QVBoxLayout(self)
        layout.setSpacing(12)
        layout.setContentsMargins(16, 16, 16, 16)
        
        # Question header
        header_layout = QHBoxLayout()
        
        prompt_label = QLabel(self._prompt)
        prompt_label.setWordWrap(True)
        prompt_label.setStyleSheet("font-size: 14px; font-weight: 500;")
        header_layout.addWidget(prompt_label, 1)
        
        points_label = QLabel(f"{self._points} pt{'s' if self._points != 1 else ''}")
        points_label.setProperty("badge", True)
        points_label.setProperty("info", True)
        header_layout.addWidget(points_label)
        
        layout.addLayout(header_layout)
        
        # Answer text area
        self._answer_text = QTextEdit()
        self._answer_text.setPlaceholderText("Write your answer here...")
        self._answer_text.setMinimumHeight(120)
        self._answer_text.setStyleSheet("font-size: 14px; padding: 10px;")
        self._answer_text.textChanged.connect(self._on_text_changed)
        self._char_counter = QLabel(f"0 / {self._max_chars}")
        self._char_counter.setAlignment(Qt.AlignmentFlag.AlignRight)
        layout.addWidget(self._answer_text)
        layout.addWidget(self._char_counter)
        layout.addStretch()
    
    def _on_text_changed(self) -> None:
        text = self._answer_text.toPlainText()
        if len(text) > self._max_chars:
            cursor = self._answer_text.textCursor()
            pos = min(cursor.position(), self._max_chars)
            self._answer_text.blockSignals(True)
            self._answer_text.setPlainText(text[:self._max_chars])
            cursor.setPosition(pos)
            self._answer_text.setTextCursor(cursor)
            self._answer_text.blockSignals(False)
            text = self._answer_text.toPlainText()

        self._char_counter.setText(f"{len(text)} / {self._max_chars}")
        self._char_counter.setStyleSheet("color: red;" if len(text) >= self._max_chars else "")
        self.answer_changed.emit(self._question_id, text.strip())
    
    def get_answer(self) -> str:
        return self._answer_text.toPlainText().strip()
    
    def set_answer(self, answer: str) -> None:
        self._answer_text.setPlainText(answer[:self._max_chars])
    
    def is_correct(self) -> bool:
        # Short answers are manually graded
        return False
    def is_valid(self) -> bool:
        return len(self.get_answer()) <= self._max_chars


# Factory function to create appropriate widget
def create_question_widget(question_data: dict) -> QuestionWidget:
    """Create the appropriate question widget based on type."""
    qtype = question_data.get("type", "")
    
    if qtype == "mcq":
        return MCQWidget(question_data)
    elif qtype == "fill_blank":
        return FillBlankWidget(question_data)
    elif qtype == "short_answer":
        return ShortAnswerWidget(question_data)
    else:
        # Fallback
        return QuestionWidget(question_data)