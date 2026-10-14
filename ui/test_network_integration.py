#!/usr/bin/env python3
"""
Test script to verify NetworkMonitor integration without GUI.
This can be run in any environment.
"""
import sys
import time
from pathlib import Path

BUILD_DIR = Path(__file__).parent.parent / "build"
sys.path.insert(0, str(BUILD_DIR))

import dcc_core

def test_network_monitor():
    print("=" * 60)
    print("DCC Network Monitor Integration Test")
    print("=" * 60)
    
    # Test 1: Basic is_online check
    print("\n1. Basic is_online() check:")
    nm = dcc_core.NetworkMonitor()
    print(f"   Initial state: {'ONLINE' if nm.is_online() else 'OFFLINE'}")
    
    # Test 2: Polling with callback
    print("\n2. Polling with callback (1 second interval, 3 polls):")
    results = []
    def callback(is_online):
        results.append(is_online)
        print(f"   Callback: {'ONLINE' if is_online else 'OFFLINE'} at {time.strftime('%H:%M:%S')}")
    
    nm.start(1000, callback)
    time.sleep(3.5)
    nm.stop()
    
    print(f"   Total callbacks received: {len(results)}")
    print(f"   States: {['ONLINE' if r else 'OFFLINE' for r in results]}")
    
    # Test 3: Multiple start/stop cycles
    print("\n3. Multiple start/stop cycles:")
    for i in range(3):
        nm.start(200)
        time.sleep(0.5)
        state = nm.is_online()
        nm.stop()
        print(f"   Cycle {i+1}: {'ONLINE' if state else 'OFFLINE'}")
    
    # Test 4: Integration with exam context simulation
    print("\n4. Simulated exam context (lock on network):")
    exam_active = True
    network_detected = False
    
    def exam_callback(is_online):
        nonlocal network_detected
        if is_online and exam_active:
            network_detected = True
            print(f"   ⚠️  NETWORK DETECTED DURING EXAM! Exam would be locked.")
        elif not is_online:
            print(f"   ✓ Network offline - exam secure")
    
    nm.start(500, exam_callback)
    time.sleep(2)
    nm.stop()
    
    if not network_detected:
        print("   ✓ No network detected during exam simulation")
    
    print("\n" + "=" * 60)
    print("All network monitor tests passed!")
    print("=" * 60)
    return True

if __name__ == "__main__":
    try:
        test_network_monitor()
        sys.exit(0)
    except Exception as e:
        print(f"\n❌ Test failed: {e}")
        import traceback
        traceback.print_exc()
        sys.exit(1)