#!/usr/bin/env python3
"""
Admin End-to-End Test
Creates test submissions, runs collation, verifies output.
Run from project root: PYTHONPATH=build python3 tests/test_admin_e2e.py
"""

import os
import sys
import json
import tempfile
import shutil

# Add build to path for dcc_core
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'build'))

try:
    import dcc_core
except ImportError:
    print("ERROR: dcc_core not found. Build the project first:")
    print("  cmake --build build -- -j$(nproc)")
    sys.exit(1)


def create_test_submissions(input_dir: str, password: str, count: int = 3):
    """Create encrypted .exam files for testing."""
    for i in range(count):
        submission = {
            'student_name': f'Student {i+1}',
            'student_id': f'STU{i+1:03d}',
            'exam_title': 'Test Exam',
            'exam_id': 'exam_001',
            'started_at': 1000000000 + i * 100,
            'submitted_at': 1000000500 + i * 100,
            'duration_seconds': 500,
            'answers': {f'q{j}': f'answer_{i}_{j}' for j in range(1, 6)}
        }
        json_data = json.dumps(submission, separators=(',', ':')).encode('utf-8')
        
        blob = dcc_core.CryptoEngine.encrypt_submission(json_data, password)
        serialized = blob.serialize()
        encrypted_bytes = bytes(serialized)
        
        filepath = os.path.join(input_dir, f'student_{i+1}.exam')
        with open(filepath, 'wb') as f:
            f.write(encrypted_bytes)
        print(f'  Created: {filepath} ({len(encrypted_bytes)} bytes)')


def verify_output(output_dir: str, expected_submissions: int, expected_checkers: int) -> bool:
    """Verify collation output structure."""
    ok = True
    
    # Check manifest
    manifest_path = os.path.join(output_dir, 'manifest.json')
    if not os.path.exists(manifest_path):
        print(f'  FAIL: manifest.json not found')
        return False
    
    with open(manifest_path) as f:
        manifest = json.load(f)
    
    if manifest.get('total_submissions') != expected_submissions:
        print(f'  FAIL: total_submissions={manifest.get("total_submissions")}, expected={expected_submissions}')
        ok = False
    else:
        print(f'  OK: total_submissions={expected_submissions}')
    
    if manifest.get('num_checkers') != expected_checkers:
        print(f'  FAIL: num_checkers={manifest.get("num_checkers")}, expected={expected_checkers}')
        ok = False
    else:
        print(f'  OK: num_checkers={expected_checkers}')
    
    # Check checker folders
    checkers = manifest.get('checkers', [])
    if len(checkers) != expected_checkers:
        print(f'  FAIL: checker count mismatch: {len(checkers)} vs {expected_checkers}')
        ok = False
    
    total_in_buckets = sum(c.get('submission_count', 0) for c in checkers)
    if total_in_buckets != expected_submissions:
        print(f'  FAIL: bucket submissions={total_in_buckets}, expected={expected_submissions}')
        ok = False
    
    # Check files exist in each checker folder
    for checker in checkers:
        folder = checker.get('folder', '')
        checker_path = os.path.join(output_dir, folder)
        
        for ext in ['.csv', '.html', '.pdf']:
            filepath = os.path.join(checker_path, f'submissions{ext}')
            if not os.path.exists(filepath):
                print(f'  FAIL: missing {filepath}')
                ok = False
            else:
                print(f'  OK: {filepath}')
        
        # Check individual submission JSONs
        for i in range(checker.get('submission_count', 0)):
            json_path = os.path.join(checker_path, f'submission_{i+1}.json')
            if not os.path.exists(json_path):
                print(f'  FAIL: missing {json_path}')
                ok = False
            else:
                print(f'  OK: {json_path}')
    
    return ok


def run_admin_collation():
    """Run full admin collation test."""
    password = 'testpass123'
    num_checkers = 2
    num_submissions = 5
    export_format = 'all'
    
    input_dir = tempfile.mkdtemp(prefix='admin_test_input_')
    output_dir = tempfile.mkdtemp(prefix='admin_test_output_')
    
    print(f'Input:  {input_dir}')
    print(f'Output: {output_dir}')
    print(f'Password: {password}')
    print(f'Checkers: {num_checkers}')
    print(f'Format:   {export_format}')
    print(f'Submissions: {num_submissions}')
    
    try:
        # 1. Create test submissions
        print('\n[1/4] Creating test submissions...')
        create_test_submissions(input_dir, password, num_submissions)
        
        # 2. Run collation
        print('\n[2/4] Running collation...')
        dcc_core.Collator.run(
            input_dir=input_dir,
            output_dir=output_dir,
            master_password=password,
            num_checkers=num_checkers,
            format=export_format
        )
        print('  Collation completed')
        
        # 3. Verify output
        print('\n[3/4] Verifying output...')
        if verify_output(output_dir, num_submissions, num_checkers):
            print('\n[4/4] ALL TESTS PASSED')
            return True
        else:
            print('\n[4/4] TESTS FAILED')
            return False
            
    except Exception as e:
        print(f'\n[ERROR] {e}')
        import traceback
        traceback.print_exc()
        return False
    finally:
        # 4. Cleanup
        print('\nCleaning up...')
        shutil.rmtree(input_dir, ignore_errors=True)
        shutil.rmtree(output_dir, ignore_errors=True)


def test_admin_collation():
    """Pytest entry point for the admin collation test."""
    assert run_admin_collation(), "Admin collation test failed"


if __name__ == '__main__':
    success = run_admin_collation()
    sys.exit(0 if success else 1)
