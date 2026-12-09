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


def test_admin_collation():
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


def test_question_paper_encrypt_decrypt():
    """Test encrypt/decrypt question paper functionality."""
    password = 'testpass123'
    
    # Create a test YAML file
    import tempfile
    import os
    import yaml
    
    test_yaml_content = """title: "Test Exam"
description: "Test exam for encryption"
duration_minutes: 60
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
      - id: "q2"
        type: "fill_blank"
        prompt: "The capital of France is ___."
        answer_key: "Paris"
"""
    
    temp_dir = tempfile.mkdtemp(prefix='qpaper_test_')
    try:
        yaml_path = os.path.join(temp_dir, 'test_exam.yaml')
        enc_path = os.path.join(temp_dir, 'test_exam.enc')
        dec_path = os.path.join(temp_dir, 'test_exam_decrypted.yaml')
        
        # Write test YAML
        with open(yaml_path, 'w') as f:
            f.write(test_yaml_content)
        
        print(f'\n[1/3] Created test YAML: {yaml_path}')
        
        # Encrypt
        print('\n[2/3] Encrypting...')
        dcc_core.CryptoEngine.encrypt_file(yaml_path, enc_path, password)
        print(f'  Encrypted to: {enc_path} ({os.path.getsize(enc_path)} bytes)')
        
        # Decrypt
        print('\n[3/3] Decrypting...')
        dcc_core.CryptoEngine.decrypt_file(enc_path, dec_path, password)
        print(f'  Decrypted to: {dec_path} ({os.path.getsize(dec_path)} bytes)')
        
        # Verify content matches
        with open(dec_path, 'r') as f:
            decrypted_content = f.read()
        
        if decrypted_content.strip() == test_yaml_content.strip():
            print('\n✓ Content matches original!')
            return True
        else:
            print('\n✗ Content mismatch!')
            print('Original:')
            print(test_yaml_content)
            print('Decrypted:')
            print(decrypted_content)
            return False
            
    except Exception as e:
        print(f'\n[ERROR] {e}')
        import traceback
        traceback.print_exc()
        return False
    finally:
        import shutil
        shutil.rmtree(temp_dir, ignore_errors=True)


def test_wrong_password():
    """Test that wrong password fails decryption."""
    password = 'correctpass'
    wrong_password = 'wrongpass'
    
    import tempfile
    import os
    
    test_content = "title: Test\nduration_minutes: 30"
    
    temp_dir = tempfile.mkdtemp(prefix='qpaper_wrongpass_')
    try:
        yaml_path = os.path.join(temp_dir, 'test.yaml')
        enc_path = os.path.join(temp_dir, 'test.enc')
        dec_path = os.path.join(temp_dir, 'test_dec.yaml')
        
        with open(yaml_path, 'w') as f:
            f.write(test_content)
        
        dcc_core.CryptoEngine.encrypt_file(yaml_path, enc_path, password)
        
        # Try to decrypt with wrong password
        try:
            dcc_core.CryptoEngine.decrypt_file(enc_path, dec_path, wrong_password)
            print('\n✗ Wrong password should have failed!')
            return False
        except Exception as e:
            print(f'\n✓ Wrong password correctly rejected: {type(e).__name__}')
            return True
            
    except Exception as e:
        print(f'\n[ERROR] {e}')
        import traceback
        traceback.print_exc()
        return False
    finally:
        import shutil
        shutil.rmtree(temp_dir, ignore_errors=True)


if __name__ == '__main__':
    print("=" * 60)
    print("Running Admin E2E Tests")
    print("=" * 60)
    
    # Run original collation test
    success = test_admin_collation()
    
    print("\n" + "=" * 60)
    print("Running Question Paper Encrypt/Decrypt Tests")
    print("=" * 60)
    
    # Run encrypt/decrypt tests
    success2 = test_question_paper_encrypt_decrypt()
    success3 = test_wrong_password()
    
    overall_success = success and success2 and success3
    
    print("\n" + "=" * 60)
    if overall_success:
        print("ALL TESTS PASSED")
    else:
        print("SOME TESTS FAILED")
    print("=" * 60)
    
    sys.exit(0 if overall_success else 1)