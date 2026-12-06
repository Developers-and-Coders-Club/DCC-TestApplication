# Test YAML Authoring Guide

This guide explains how to write the test paper YAML file that DCC Exam loads.
The rules below match exactly what `src/parser.cpp` enforces; if a rule is not
listed here, the parser does not check it.

## Where the file is used

- The app opens it via **Student Mode → Select Test File** (accepts `.yaml` and `.yml`).
- It is parsed by `dcc_core.TestParser.parse(path)`.
- `sample_test.yaml` in the project root is a working example.
- Invalid files raise an error that is shown in the app's "Error Loading Test" dialog.

## Minimal working example

```yaml
title: "Sample Test"
sections:
  - name: "Section A"
    questions:
      - id: "q1"
        type: "mcq"
        prompt: "What is 2+2?"
        answer_key: "a"
        options:
          - id: "a"
            text: "4"
          - id: "b"
            text: "5"
```

## Full example (all question types)

```yaml
title: "Introduction to Biology"
description: "Midterm examination"
duration_minutes: 60
available_from: "2026-12-10T09:00:00"

sections:
  - name: "Multiple Choice"
    questions:
      - id: "q1"
        type: "mcq"
        prompt: "Which organelle produces energy in a cell?"
        answer_key: "b"
        points: 2
        options:
          - id: "a"
            text: "Nucleus"
          - id: "b"
            text: "Mitochondrion"
          - id: "c"
            text: "Ribosome"
          - id: "d"
            text: "Golgi apparatus"

      - id: "q2"
        type: "mcq"
        prompt: "Water is made of hydrogen and ___."
        answer_key: "a"
        options:
          - id: "a"
            text: "Oxygen"
          - id: "b"
            text: "Carbon"

  - name: "Fill in the Blank"
    questions:
      - id: "q1"
        type: "fill_blank"
        prompt: "The capital of France is ___."
        answer_key: "Paris"
        points: 1

  - name: "Short Answer"
    questions:
      - id: "q1"
        type: "short_answer"
        prompt: "Explain photosynthesis briefly."
        answer_key: "Plants convert light energy into chemical energy."
        points: 5
```

## Schema reference

### Root fields

| Field | Required | Type | Rules |
|-------|----------|------|-------|
| `title` | Yes | string | Must be non-empty. |
| `description` | No | string | Defaults to empty. |
| `duration_minutes` | No | integer | Defaults to `0`. Must be `>= 0`. The UI uses this value directly as the exam timer, so set a positive number. |
| `available_from` | No | string | Optional scheduled start time. Format: `YYYY-MM-DDTHH:MM:SS` (local time, no timezone). Example: `2026-12-10T09:00:00`. Test is inaccessible until this time; a fullscreen countdown is shown. Invalid format causes a parse error. |
| `sections` | Yes | list | Must contain at least one section. |

The root must be a YAML map. An empty file, a file containing only comments, or
a non-map root is rejected.

### Section fields

| Field | Required | Type | Rules |
|-------|----------|------|-------|
| `name` | Yes | string | Must be non-empty. Must be unique across all sections. |
| `questions` | Yes | list | Must contain at least one question. |

### Question fields

| Field | Required | Type | Rules |
|-------|----------|------|-------|
| `id` | Yes | string | Must be non-empty. Must be unique **within its section** (the same `id` may appear in different sections). |
| `type` | Yes | string | Exactly one of `mcq`, `fill_blank`, `short_answer`. |
| `prompt` | Yes | string | Must be non-empty. |
| `answer_key` | See below | string | Required for `mcq`. Optional for `fill_blank` and `short_answer`. |
| `points` | No | integer | Defaults to `1`. Use a positive integer. |
| `options` | Only for `mcq` | list | Required for `mcq`; forbidden on other types. |

### Option fields (MCQ only)

| Field | Required | Type | Rules |
|-------|----------|------|-------|
| `id` | Yes | string | Must be non-empty. Must be unique within the question. Used as the submitted answer value. |
| `text` | Yes | string | Must be non-empty. Text shown to the student. |

An MCQ must have **at least 2 options**, and its `answer_key` must exactly match
one of the option `id` values.

## Validation rules (and the errors you will see)

| Rule | Example error |
|------|---------------|
| Root must be a non-empty map | `YAML file is empty or contains only comments`, `Root must be a YAML map` |
| `title` required and non-empty | `root: missing required field 'title'`, `root: 'title' cannot be empty` |
| `sections` required, non-empty list | `root: missing required field 'sections'`, `root: test must have at least one section` |
| Section `name` required and unique | `root:section[0]: missing required field 'name'`, `root: duplicate section name 'X'` |
| Section `questions` required, non-empty | `root:section[0]: missing required field 'questions'`, `root:section[0]: section must have at least one question` |
| Question `id`, `type`, `prompt` required | `root:section[0]:question[0]: question 'id' cannot be empty` |
| `type` must be known | `invalid question type 'essay' (must be: mcq, fill_blank, short_answer)` |
| Question `id` unique within section | `root:section[0]: duplicate question id 'q1' in section` |
| MCQ needs at least 2 options | `MCQ question requires at least 2 options` |
| Option `id`/`text` required and unique | `option 0 has empty 'id'`, `duplicate option id 'a'` |
| MCQ `answer_key` required and must match an option id | `MCQ question requires 'answer_key'`, `answer_key 'z' does not match any option id` |
| Non-MCQ must not have `options` | `question type 'fill_blank' must not have 'options'` |
| `duration_minutes` cannot be negative | `root: 'duration_minutes' cannot be negative` |
| Strings must be scalars, numbers must be integers | `field 'prompt' must be a string`, `field 'points' must be an integer` |

## Things to know

- **Duplicate question IDs are only checked inside a section.** If your app
  logic expects globally unique question IDs, make them unique across the whole
  file yourself (e.g. `s1q1`, `s2q1`).
- **Unknown fields are ignored silently.** Only the fields listed above are read.
- **`case_sensitive` and `max_chars` are not supported by the parser.** The UI
  code can display them, but the parser never reads them from YAML, so adding
  them to the file has no effect.
- **`answer_key` for `fill_blank` / `short_answer` is optional** but recommended;
  it is stored for grading reference.
- **`points` is not range-checked.** The parser accepts `0` or negative values,
  but use a positive integer so scoring behaves as expected.
- **Indentation matters.** Use spaces (2 per level), never tabs.
- **Quote prompts and answers** that contain `:`, `#`, or leading/trailing
  spaces to avoid YAML interpretation surprises.
- **`available_from` uses local machine time.** The scheduled time is interpreted in the
  test-taker's local timezone. No timezone offset is supported (e.g. `Z` or `+02:00`).
  The parser validates the calendar date (leap years, month lengths, etc.).
- **Scheduled tests show a fullscreen countdown.** Before the scheduled time,
  students see a countdown timer; when it reaches zero, the exam starts automatically.
  Cancelling returns to the welcome screen.
