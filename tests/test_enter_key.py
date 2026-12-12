"""Regression tests for Enter-key dialog actions and retryable exam submission."""

import os
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import Mock, patch

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtTest import QTest
from PyQt6.QtWidgets import (
    QApplication, QFileDialog, QLineEdit, QMessageBox, QWidget
)

from ui.dialogs.student_info import StudentInfoDialog
from ui.main_window import MainWindow
from ui.widgets.student_view import StudentExamView


class EnterKeyRegressionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def test_student_info_enter_moves_to_id_then_submits(self):
        with patch.object(StudentInfoDialog, "_on_submit") as submit:
            dialog = StudentInfoDialog()
            dialog._name_input.setText("Ada Lovelace")
            dialog._id_input.setText("STU-1")
            dialog.show()
            self.app.processEvents()
            dialog._name_input.setFocus()
            self.app.processEvents()

            QTest.keyClick(dialog._name_input, Qt.Key.Key_Return)
            submit.assert_not_called()
            QTest.keyClick(dialog._id_input, Qt.Key.Key_Return)

            submit.assert_called_once_with()
        dialog.deleteLater()

    def _submit_modal_with_enter(self, enter_index):
        def enter_password():
            dialog = QApplication.activeModalWidget()
            if dialog is None:
                return
            try:
                fields = dialog.findChildren(QLineEdit)
                password = "exam-password" if len(fields) == 1 else "submission-password"
                for field in fields:
                    field.setText(password)
                for field in fields:
                    if not dialog.isVisible():
                        break
                    field.setFocus()
                    QTest.keyClick(field, Qt.Key.Key_Return)
            finally:
                if dialog.isVisible():
                    dialog.reject()

        QTimer.singleShot(0, enter_password)
        return enter_index()

    def test_decryption_password_enter_opens_exam(self):
        parent = QWidget()
        result = self._submit_modal_with_enter(
            lambda: MainWindow._get_decryption_password(parent)
        )
        self.assertEqual(result, ("exam-password", True))
        parent.deleteLater()

    def test_submission_password_enter_advances_and_submits(self):
        parent = QWidget()
        result = self._submit_modal_with_enter(
            lambda: MainWindow._get_submission_password(parent)
        )
        self.assertEqual(result, ("submission-password", True))
        parent.deleteLater()

    def test_failed_submission_can_resume_exam_without_losing_answers(self):
        class AnswerWidget:
            question_id = "q1"

            @staticmethod
            def get_answer():
                return "saved answer"

        view = StudentExamView()
        view._question_widgets = [AnswerWidget()]
        view._exam_duration_seconds = 120
        view._timer.reset(120)
        view._timer.start()
        view._exam_started = True
        submitted = []
        handler = SimpleNamespace(
            _student_exam_view=view,
            _get_submission_password=lambda: ("password", True),
            show_welcome=Mock(),
        )
        view.export_submission = Mock(return_value=b"encrypted submission")

        def handle_submission(data):
            submitted.append(data)
            self.assertTrue(view._submission_pending)
            self.assertTrue(view._timer.is_paused)
            MainWindow._on_exam_submitted(handler, data)

        view.exam_submitted.connect(handle_submission)
        with patch.object(QFileDialog, "getSaveFileName", return_value=("", "")), \
                patch.object(QMessageBox, "warning"):
            view._submit_exam()

        self.assertEqual(submitted[0]["answers"], {"q1": "saved answer"})
        self.assertTrue(view._exam_started)
        self.assertFalse(view._submission_pending)
        self.assertTrue(view._timer.is_running)
        handler.show_welcome.assert_not_called()
        view.complete_submission()
        view.deleteLater()

    def test_successful_submission_saves_file_before_completing_exam(self):
        view = Mock()
        view.export_submission.return_value = b"encrypted submission"
        handler = SimpleNamespace(
            _student_exam_view=view,
            _get_submission_password=lambda: ("password", True),
            _show_submission_success=Mock(),
            show_welcome=Mock(),
        )
        submission_data = {"student_name": "Ada Lovelace"}

        with tempfile.TemporaryDirectory() as output_dir:
            file_path = os.path.join(output_dir, "submission.exam")
            with patch.object(
                QFileDialog, "getSaveFileName", return_value=(file_path, "")
            ):
                MainWindow._on_exam_submitted(handler, submission_data)

            with open(file_path, "rb") as submission_file:
                self.assertEqual(submission_file.read(), b"encrypted submission")

        view.complete_submission.assert_called_once_with()
        handler._show_submission_success.assert_called_once_with(file_path)
        handler.show_welcome.assert_called_once_with()


if __name__ == "__main__":
    unittest.main()
