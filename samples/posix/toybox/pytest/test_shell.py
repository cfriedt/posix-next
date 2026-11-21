# SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
# SPDX-License-Identifier: Apache-2.0
"""The toybox sample's interactive shell, driven over the console."""

import re
import time

import pytest
from twister_harness import DeviceAdapter, Shell

# toysh's prompt names the user and the host: PS1 from the sample's environment
PROMPT = 'root@zephyr'


@pytest.fixture(scope='module')
def sh(dut: DeviceAdapter) -> Shell:
    shell = Shell(dut, prompt=PROMPT, timeout=30)
    assert shell.wait_for_prompt(timeout=120), 'the shell did not prompt'
    return shell


def output(lines: list[str]) -> str:
    return '\n'.join(lines)


def has_line(lines: list[str], text: str) -> bool:
    """whether a line of the output is exactly text (the echoed command is a line too)"""
    return any(line.strip() == text for line in lines)


def test_prompt(sh: Shell):
    """the prompt names the user, the host and the working directory"""
    lines = sh.exec_command('cd /tmp')
    assert any(PROMPT in line and '/tmp' in line for line in lines), output(lines)
    sh.exec_command('cd /')


def test_script_by_name(sh: Shell):
    """an executable script runs by its path: with #! through its interpreter, without as sh"""
    sh.exec_command("printf '#!/bin/sh\\necho shebang-ran\\n' > /tmp/s.sh; chmod +x /tmp/s.sh")
    assert 'shebang-ran' in output(sh.exec_command('/tmp/s.sh'))
    sh.exec_command("printf 'echo plain-ran\\n' > /tmp/p.sh; chmod +x /tmp/p.sh")
    assert 'plain-ran' in output(sh.exec_command('/tmp/p.sh'))


def test_background_output(sh: Shell, dut: DeviceAdapter):
    """a background job's output reaches the console while the shell waits for input"""
    sh.exec_command("sh -c 'sleep 1; echo background-done' &")
    lines = dut.readlines_until(regex='background-done', timeout=15)
    assert any('background-done' in line for line in lines), output(lines)


def test_ctrl_c(sh: Shell, dut: DeviceAdapter):
    """Ctrl-C interrupts the command the shell runs, and the shell goes on"""
    dut.clear_buffer()
    dut.write(b'sleep 60\n')
    time.sleep(2)
    start = time.time()
    dut.write(b'\x03')
    assert sh.wait_for_prompt(timeout=15), 'no prompt after Ctrl-C'
    assert time.time() - start < 10, 'Ctrl-C did not interrupt sleep'
    assert 'still-here' in output(sh.exec_command('echo still-here'))


def test_network(sh: Shell):
    """the user-mode network's gateway answers, and the hosts database resolves localhost"""
    assert 'bytes from 10.0.2.2' in output(sh.exec_command('ping -4 -c 1 10.0.2.2', timeout=20))
    assert 'bytes from 127.0.0.1' in output(sh.exec_command('ping -4 -c 1 localhost', timeout=20))


def test_large_printout(sh: Shell):
    """a large printout of buffered output is not slowed by per-character locking"""
    lines = sh.exec_command('time -p readelf -s /bin/toybox > /tmp/sym.txt', timeout=60)
    real = [float(m.group(1)) for m in (re.search(r'real ([0-9.]+)', line) for line in lines) if m]
    assert real and real[0] < 10, output(lines)


def test_builtin_pipeline(sh: Shell):
    """a command the shell may run itself runs alongside the next segment: it can fill the pipe"""
    lines = sh.exec_command("printf '%0600d\\n' 0 | wc -c", timeout=20)
    assert has_line(lines, '601'), output(lines)
    lines = sh.exec_command('time -p seq 2000 | tail -1', timeout=20)
    assert has_line(lines, '2000'), output(lines)


def test_long_loop(sh: Shell):
    """thousands of commands, and background jobs, do not exhaust the shell's heap"""
    lines = sh.exec_command('j=0; while [ $j -lt 3000 ]; do j=$((j+1)); done; echo loop-$j', timeout=120)
    assert has_line(lines, 'loop-3000'), output(lines)
    lines = sh.exec_command(
        'i=0; while [ $i -lt 100 ]; do i=$((i+1)); true & true & wait; done; echo jobs-$i', timeout=120
    )
    assert has_line(lines, 'jobs-100'), output(lines)


def test_dev_null(sh: Shell):
    """the device nodes the sample makes: output thrown away, zeros to read, a character device"""
    lines = sh.exec_command('readelf -h /bin/toybox > /dev/null; echo rc-$?')
    assert has_line(lines, 'rc-0'), output(lines)
    lines = sh.exec_command('head -c 4 /dev/zero | wc -c')
    assert has_line(lines, '4'), output(lines)
    lines = sh.exec_command('ls -l /dev/null')
    assert any(line.startswith('crw') and '1,' in line for line in lines), output(lines)


def test_build_time(sh: Shell):
    """the clock starts at the time the image was built, as do the files the sample installs"""
    lines = sh.exec_command('date +%Y; ls -l /etc/motd')
    assert not any('1970' in line for line in lines), output(lines)


def test_full_disk(sh: Shell):
    """a command that fills the disk through a redirection leaves the shell's output working"""
    lines = sh.exec_command('yes > /tmp/y', timeout=120)
    assert any('No space left' in line for line in lines), output(lines)
    lines = sh.exec_command('echo after-full')
    assert has_line(lines, 'after-full'), output(lines)
    lines = sh.exec_command('rm /tmp/y; echo after-rm')
    assert has_line(lines, 'after-rm'), output(lines)
