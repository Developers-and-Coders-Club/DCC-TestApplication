"""
Student Exam View - Main exam taking interface.

Displays questions with navigation, timer, progress bar, and submit functionality.
Uses independent timer and progress widgets.
"""

from PyQt6.QtWidgets import (
    QWidget, QVBoxLayout, QHBoxLayout, QLabel, QPushButton,
    QScrollArea, QFrame, QMessageBox
)
from PyQt6.QtCore import Qt, QTimer, pyqtSignal

from ui.utils.styles import COLORS
from ui.widgets.question_widget import create_question_widget, QuestionWidget
from ui.widgets.timer import CountdownTimer
from ui.widgets.progress import CompactProgressBar, ExamProgressBar


class StudentExamView(QWidget):
    """Main student exam taking interface."""
    
    # Signals
    exam_submitted = pyqtSignal(dict)  # Emits submission data
    exam_cancelled = pyqtSignal()      # Emits when user cancels
    
    def __init__(self, parent=None):
        super().__init__(parent)
        self._test_paper = None
        self._student_info = {}
        self._current_question_index = 0
        self._question_widgets = []
        self._answers = {}  # question_id -> answer
        self._exam_duration_seconds = 0
        self._auto_save_timer = None
        self._exam_started = False
        self._submission_pending = False
        self._init_ui()
    
    def _init_ui(self) -> None:
        """Initialize the user interface."""
        main_layout = QVBoxLayout(self)
        main_layout.setSpacing(0)
        main_layout.setContentsMargins(0, 0, 0, 0)
        
        # Top bar: Exam title + Timer + Compact Progress
        self._top_bar = self._create_top_bar()
        main_layout.addWidget(self._top_bar)
        
        # Question navigator (full progress bar with navigator)
        self._progress_navigator = ExamProgressBar()
        self._progress_navigator.question_selected.connect(self._go_to_question)
        main_layout.addWidget(self._progress_navigator)
        
        # Question area (scrollable)
        self._question_area = self._create_question_area()
        main_layout.addWidget(self._question_area, 1)  # Stretch
        
        # Bottom bar: Navigation buttons + Submit
        self._bottom_bar = self._create_bottom_bar()
        main_layout.addWidget(self._bottom_bar)
        
        # Initially hide exam UI
        self._set_exam_ui_visible(False)
    
    def _create_top_bar(self) -> QWidget:
        """Create top bar with exam title, timer, and compact progress."""
        bar = QFrame()
        bar.setProperty("card", True)
        bar.setFixedHeight(80)
        layout = QHBoxLayout(bar)
        layout.setContentsMargins(16, 8, 16, 8)
        layout.setSpacing(16)
        
        # Exam title
        self._exam_title = QLabel("No exam loaded")
        self._exam_title.setProperty("heading", True)
        self._exam_title.setStyleSheet("font-size: 18px;")
        layout.addWidget(self._exam_title, 1)
        
        # Timer (prominent)
        self._timer = CountdownTimer(
            duration_seconds=3600,
            warning_threshold=300,   # 5 minutes
            critical_threshold=60    # 1 minute
        )
        self._timer.time_up.connect(self._on_time_up)
        layout.addWidget(self._timer)
        
        # Compact progress bar
        self._compact_progress = CompactProgressBar()
        self._compact_progress.setFixedWidth(250)
        layout.addWidget(self._compact_progress)
        
        return bar
    
    def _create_question_area(self) -> QScrollArea:
        """Create scrollable question display area."""
        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        scroll.setVerticalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAsNeeded)
        scroll.setStyleSheet("""
            QScrollArea { border: none; background-color: transparent; }
            QScrollArea > QWidget > QWidget { background-color: transparent; }
        """)
        
        self._question_container = QWidget()
        self._question_layout = QVBoxLayout(self._question_container)
        self._question_layout.setContentsMargins(16, 16, 16, 16)
        self._question_layout.setSpacing(0)
        
        # Placeholder when no question
        self._no_question_label = QLabel("No exam loaded")
        self._no_question_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self._no_question_label.setProperty("muted", True)
        self._question_layout.addWidget(self._no_question_label)
        
        scroll.setWidget(self._question_container)
        return scroll
    
    def _create_bottom_bar(self) -> QWidget:
        """Create bottom navigation bar."""
        bar = QFrame()
        bar.setProperty("card", True)
        bar.setFixedHeight(70)
        layout = QHBoxLayout(bar)
        layout.setContentsMargins(16, 8, 16, 8)
        layout.setSpacing(12)
        
        # Previous button
        self._btn_prev = QPushButton("← Previous")
        self._btn_prev.setMinimumSize(120, 44)
        self._btn_prev.clicked.connect(self._go_previous)
        self._btn_prev.setEnabled(False)
        layout.addWidget(self._btn_prev)
        
        layout.addStretch()
        
        # Question indicator
        self._current_q_label = QLabel("Question 0 of 0")
        self._current_q_label.setProperty("muted", True)
        layout.addWidget(self._current_q_label)
        
        layout.addStretch()
        
        # Next button
        self._btn_next = QPushButton("Next →")
        self._btn_next.setMinimumSize(120, 44)
        self._btn_next.clicked.connect(self._go_next)
        self._btn_next.setEnabled(False)
        layout.addWidget(self._btn_next)
        
        # Submit button (initially hidden)
        self._btn_submit = QPushButton("Submit Exam")
        self._btn_submit.setProperty("primary", True)
        self._btn_submit.setMinimumSize(140, 44)
        self._btn_submit.clicked.connect(self._on_submit_clicked)
        self._btn_submit.setVisible(False)
        layout.addWidget(self._btn_submit)
        
        return bar
    
    def _set_exam_ui_visible(self, visible: bool) -> None:
        """Show/hide exam UI elements."""
        self._top_bar.setVisible(visible)
        self._progress_navigator.setVisible(visible)
        self._question_area.setVisible(visible)
        self._bottom_bar.setVisible(visible)
        self._no_question_label.setVisible(not visible)
    
    def load_exam(self, test_paper, student_info: dict) -> None:
        """
        Load exam data and prepare UI.
        
        Args:
            test_paper: Parsed TestPaper object from dcc_core
            student_info: Dict with student_name, student_id, etc.
        """
        self._test_paper = test_paper
        self._student_info = student_info
        self._current_question_index = 0
        self._answers = {}
        self._submission_pending = False
        
        # Build question widgets
        self._build_question_widgets()
        
        # Setup progress navigator
        total_questions = len(self._question_widgets)
        self._progress_navigator.set_total_questions(total_questions)
        
        # Configure timer
        self._exam_duration_seconds = getattr(test_paper, 'duration_minutes', 60) * 60
        self._timer.reset(self._exam_duration_seconds)
        
        # Update UI
        self._exam_title.setText(getattr(test_paper, 'title', 'Untitled Exam'))
        self._update_question_display()
        self._update_progress()
        self._update_navigation_buttons()
        
        # Show exam UI
        self._set_exam_ui_visible(True)
        
        # Start timer
        self._timer.start()
        
        # Start auto-save
        self._start_auto_save()
        
        self._exam_started = True
    
    def _build_question_widgets(self) -> None:
        """Create question widgets for all questions."""
        # Clear existing
        for widget in self._question_widgets:
            widget.deleteLater()
        self._question_widgets = []
        
        # Clear layout
        while self._question_layout.count():
            item = self._question_layout.takeAt(0)
            if item.widget():
                item.widget().deleteLater()
        
        # Get all questions from all sections
        questions = []
        if self._test_paper:
            for section in getattr(self._test_paper, 'sections', []):
                for question in getattr(section, 'questions', []):
                    questions.append((section, question))
        
        # Create widgets
        for section, question in questions:
            # Convert question to dict
            q_data = {
                'id': getattr(question, 'id', ''),
                'type': getattr(question, 'type', ''),
                'prompt': getattr(question, 'prompt', ''),
                'points': getattr(question, 'points', 1),
            }
            
            # Add type-specific fields
            if q_data['type'] == 'mcq':
                q_data['options'] = [
                    {'id': getattr(opt, 'id', f'opt_{i}'), 'text': getattr(opt, 'text', '')}
                    for i, opt in enumerate(getattr(question, 'options', []))
                ]
                q_data['answer_key'] = getattr(question, 'answer_key', '')
            elif q_data['type'] == 'fill_blank':
                q_data['answer_key'] = getattr(question, 'answer_key', '')
                q_data['case_sensitive'] = getattr(question, 'case_sensitive', False)
            elif q_data['type'] == 'short_answer':
                q_data['answer_key'] = getattr(question, 'answer_key', '')
            
            widget = create_question_widget(q_data)
            widget.answer_changed.connect(self._on_answer_changed)
            self._question_widgets.append(widget)
            self._question_layout.addWidget(widget)
        
        # Add stretch at end
        self._question_layout.addStretch()
    
    def _update_question_display(self) -> None:
        """Show current question, hide others."""
        for i, widget in enumerate(self._question_widgets):
            widget.setVisible(i == self._current_question_index)
        
        # Update current question label
        total = len(self._question_widgets)
        self._current_q_label.setText(f"Question {self._current_question_index + 1} of {total}")
        
        # Update progress navigator
        self._progress_navigator.set_current_question(self._current_question_index)
        
        # Update navigator button states (answered marking)
        answered_indices = set()
        for i, widget in enumerate(self._question_widgets):
            qid = widget.question_id
            if qid in self._answers and self._answers[qid]:
                answered_indices.add(i)
        self._progress_navigator.set_answers(answered_indices)
    
    def _update_progress(self) -> None:
        """Update progress bar and label."""
        total = len(self._question_widgets)
        answered = sum(1 for qid, ans in self._answers.items() if ans)
        
        # Update compact progress in top bar
        self._compact_progress.update_progress(self._current_question_index, total, answered)
        
        # Update progress navigator (also updates its own progress bar)
        self._progress_navigator.set_answers(
            {i for i, w in enumerate(self._question_widgets) if self._answers.get(w.question_id)}
        )
        
        # Show submit button on last question
        self._btn_submit.setVisible(self._current_question_index == total - 1)
    
    def _update_navigation_buttons(self) -> None:
        """Update prev/next button states."""
        total = len(self._question_widgets)
        self._btn_prev.setEnabled(self._current_question_index > 0)
        self._btn_next.setEnabled(self._current_question_index < total - 1)
    
    def _go_previous(self) -> None:
        """Go to previous question."""
        if self._current_question_index > 0:
            self._current_question_index -= 1
            self._update_question_display()
            self._update_navigation_buttons()
            self._update_progress()
    
    def _go_next(self) -> None:
        """Go to next question."""
        total = len(self._question_widgets)
        if self._current_question_index < total - 1:
            self._current_question_index += 1
            self._update_question_display()
            self._update_navigation_buttons()
            self._update_progress()
    
    def _go_to_question(self, index: int) -> None:
        """Jump to specific question."""
        if 0 <= index < len(self._question_widgets):
            self._current_question_index = index
            self._update_question_display()
            self._update_navigation_buttons()
            self._update_progress()
    
    def _on_answer_changed(self, question_id: str, answer) -> None:
        """Handle answer change from question widget."""
        self._answers[question_id] = answer
        self._update_progress()
    
    def _start_auto_save(self) -> None:
        """Start auto-save timer (every 30 seconds)."""
        if self._auto_save_timer is None:
            self._auto_save_timer = QTimer(self)
            self._auto_save_timer.setInterval(30000)
            self._auto_save_timer.timeout.connect(self._auto_save)
        self._auto_save_timer.start()
    
    def _auto_save(self) -> None:
        """Auto-save draft answers."""
        for widget in self._question_widgets:
            qid = widget.question_id
            self._answers[qid] = widget.get_answer()
        print(f"Auto-saved: {len(self._answers)} answers")
    
    def _on_submit_clicked(self) -> None:
        """Handle submit button click - show confirmation."""
        total = len(self._question_widgets)
        answered = sum(1 for ans in self._answers.values() if ans)
        unanswered = total - answered
        
        msg = f"Submit exam?\n\nAnswered: {answered}/{total}"
        if unanswered > 0:
            msg += f"\nUnanswered: {unanswered}"
            msg += "\n\nAre you sure you want to submit?"
        
        reply = QMessageBox.question(
            self, "Submit Exam", msg,
            QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No,
            QMessageBox.StandardButton.No
        )
        
        if reply == QMessageBox.StandardButton.Yes:
            self._submit_exam()
    
    def _submit_exam(self) -> None:
        """Finalize and emit submission data for export."""
        if not self._exam_started or self._submission_pending:
            return

        self._submission_pending = True
        self._timer.pause()
        if self._auto_save_timer:
            self._auto_save_timer.stop()
        
        # Collect final answers
        final_answers = {}
        for widget in self._question_widgets:
            qid = widget.question_id
            final_answers[qid] = widget.get_answer()
        
        # Build submission data
        import time
        import uuid
        
        submission = {
            'student_name': self._student_info.get('name', ''),
            'student_id': self._student_info.get('id', ''),
            'exam_title': getattr(self._test_paper, 'title', ''),
            'exam_id': getattr(self._test_paper, 'id', str(uuid.uuid4())),
            'started_at': self._student_info.get('started_at', int(time.time())),
            'submitted_at': int(time.time()),
            'duration_seconds': self._exam_duration_seconds - self._timer.remaining_seconds,
            'answers': final_answers,
        }
        
        self.exam_submitted.emit(submission)

    def resume_after_submission_cancelled(self) -> None:
        """Resume the active exam when its submission was not saved."""
        if not self._submission_pending:
            return

        self._submission_pending = False
        self._timer.resume()
        if self._exam_started:
            self._start_auto_save()

    def complete_submission(self) -> None:
        """Stop the exam after its encrypted submission has been saved."""
        self._submission_pending = False
        self._exam_started = False
        self._timer.stop()
        if self._auto_save_timer:
            self._auto_save_timer.stop()
    
    def export_submission(self, master_password: str) -> bytes | None:
        """
        Encrypt submission and return encrypted blob as serialized bytes.
        
        Args:
            master_password: Password for encryption
            
        Returns:
            Serialized encrypted blob bytes, or None if encryption fails
        """
        try:
            import dcc_core
            import json
            
            # Get submission data
            submission = self.get_submission_data()
            json_data = json.dumps(submission, separators=(',', ':')).encode('utf-8')
            
            # Encrypt using CryptoEngine
            encrypted_blob = dcc_core.CryptoEngine.encrypt_submission(json_data, master_password)
            
            # Return serialized bytes (serialize() returns list, convert to bytes)
            serialized = encrypted_blob.serialize()
            return bytes(serialized)
        except Exception as e:
            print(f"Encryption failed: {e}")
            return None
    
    def _on_time_up(self) -> None:
        """Handle exam time expiration."""
        QMessageBox.information(
            self, "Time's Up!",
            "The exam time has expired. Your answers will be submitted automatically."
        )
        self._submit_exam()
    
    def get_submission_data(self) -> dict:
        """Get current submission data (for manual submit)."""
        final_answers = {}
        for widget in self._question_widgets:
            qid = widget.question_id
            final_answers[qid] = widget.get_answer()
        
        import time
        import uuid
        
        return {
            'student_name': self._student_info.get('name', ''),
            'student_id': self._student_info.get('id', ''),
            'exam_title': getattr(self._test_paper, 'title', ''),
            'exam_id': getattr(self._test_paper, 'id', str(uuid.uuid4())),
            'started_at': self._student_info.get('started_at', int(time.time())),
            'submitted_at': int(time.time()),
            'duration_seconds': self._exam_duration_seconds - self._timer.remaining_seconds,
            'answers': final_answers,
        }
    
    def closeEvent(self, event) -> None:
        """Clean up on close."""
        self._timer.stop()
        if self._auto_save_timer:
            self._auto_save_timer.stop()
        super().closeEvent(event)


# Test function
def test_student_exam_view():
    """Quick test of the StudentExamView."""
    from PyQt6.QtWidgets import QApplication
    app = QApplication([])
    
    from ui.utils.styles import apply_stylesheet
    apply_stylesheet(app)
    
    # Create a mock test paper
    class MockQuestion:
        def __init__(self, qid, qtype, prompt, points=1, **kwargs):
            self.id = qid
            self.type = qtype
            self.prompt = prompt
            self.points = points
            for k, v in kwargs.items():
                setattr(self, k, v)
    
    class MockOption:
        def __init__(self, oid, text):
            self.id = oid
            self.text = text
    
    class MockSection:
        def __init__(self, name, questions):
            self.name = name
            self.questions = questions
    
    class MockTestPaper:
        def __init__(self):
            self.title = "Sample Test"
            self.id = "test_001"
            self.duration_minutes = 30
            self.sections = [
                MockSection("Section A", [
                    MockQuestion("q1", "mcq", "What is 2+2?", 2,
                        options=[MockOption("a", "4"), MockOption("b", "5")],
                        answer_key="a"),
                    MockQuestion("q2", "fill_blank", "Capital of France is ___.", 1,
                        answer_key="Paris", case_sensitive=False),
                    MockQuestion("q3", "short_answer", "Explain photosynthesis.", 5,
                        answer_key="Process by which plants convert light to energy."),
                ])
            ]
    
    test_paper = MockTestPaper()
    student_info = {'name': 'John Doe', 'id': 'STU001', 'started_at': int(time.time())}
    
    view = StudentExamView()
    view.load_exam(test_paper, student_info)
    view.resize(900, 700)
    view.show()
    
    def check():
        print('Exam loaded:', view._exam_title.text())
        print('Questions:', len(view._question_widgets))
        print('Timer:', view._timer.get_formatted_time())
        print('Progress:', view._compact_progress._bar.value())
        print('Navigator total:', view._progress_navigator.total_questions)
        app.quit()
    
    import time
    QTimer.singleShot(1000, check)
    app.exec()
    print("Test passed!")


if __name__ == "__main__":
    test_student_exam_view()