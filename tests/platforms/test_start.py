"""First starts in the iPad simulator and retries on Linux."""
import io
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

from tests.platforms import github, simulator, start

TRACE = """Thread 1 (Thread 0x10 (LWP 11) "beyond"):
#0  __pthread_cond_wait (cond=0x9)
Thread 2 (Thread 0x20 (LWP 12) "llvmpipe-0"):
#0  futex_wait ()
#1  0x1234 in ___pthread_cond_broadcast (cond=0x9)
"""


class SimulatorTests(unittest.TestCase):
    def test_ipad_uses_the_primary_package(self):
        with patch.object(subprocess, 'run') as download:
            download.return_value.stdout = b'package'
            self.assertEqual(simulator.load(None), b'package')
            self.assertIn('https://github.com' + github.ORIGINAL, download.call_args.args[0])

    def test_ipad_with_a_local_package(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(subprocess, 'run') as download:
            package = Path(folder) / 'zeldadoi.zip'
            package.write_bytes(b'local')
            self.assertEqual(simulator.load(package), b'local')
            download.assert_not_called()


class StartTests(unittest.TestCase):
    def starts(self, trace, second=0):
        with tempfile.TemporaryDirectory() as folder, patch.object(sys, 'platform', 'linux'), redirect_stdout(io.StringIO()) as log:
            out = Path(folder)
            timeout = subprocess.TimeoutExpired('game', 600)

            def gdb(command, stdout, **options):
                stdout.write(trace)
                return subprocess.CompletedProcess(command, 0)

            with (patch.object(start, 'MAC', False), patch.object(start.shutil, 'which', return_value='gdb' if trace is not None else None),
                  patch.object(subprocess, 'run', side_effect=gdb), patch.object(subprocess, 'Popen') as launch, patch.object(start, 'end')):
                launch.return_value.poll.return_value = None
                launch.return_value.wait.side_effect = [timeout, -15, timeout, -15] if second is None else [timeout, -15, second]
                code = start.run({'args': ['game']}, start.WALK, 600, out)
            if launch.call_count == 2:
                self.assertEqual((out / 'first-after-600-s.txt').read_text(), trace)
            return code, [call.kwargs['args'] for call in launch.call_args_list], log.getvalue()

    def test_only_the_broadcast_in_the_llvmpipe_thread_gets_a_second_start(self):
        code, commands, log = self.starts(TRACE)
        self.assertEqual(code, 0)
        self.assertEqual(len(commands), 2)
        self.assertEqual(commands[0], commands[1])
        self.assertIn('Starting the same program once more', log)
        for trace in (None, '', TRACE.replace('broadcast', 'wait'), TRACE.replace('llvmpipe-0', 'beyond'),
                      TRACE.replace('broadcast', 'wait').replace('wait (cond', 'broadcast (cond', 1)):
            with self.subTest(trace=trace):
                code, commands, log = self.starts(trace)
                self.assertIsNone(code)
                self.assertEqual(len(commands), 1)

    def test_the_second_result_stands_even_if_it_hangs_again(self):
        for result in (None, 1):
            with self.subTest(result=result):
                code, commands, log = self.starts(TRACE, result)
                self.assertEqual(code, result)
                self.assertEqual(len(commands), 2)
