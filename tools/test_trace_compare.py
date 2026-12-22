"""Regression tests for trace_compare.py using in-memory replay captures."""
import io
import struct
import sys
import unittest
from contextlib import redirect_stderr, redirect_stdout
from unittest.mock import patch

if __package__:
    from . import trace_compare
else:
    import trace_compare


HEADER = ('# OpenHellbender frame log 3: frame, virtual ms, picture hash, data hash '
          '(FNV-1a 64), watched: 0050CC58 0050CC5C 005112E8\n')
ROW1 = '1 12.000 2a12e942562a4c58 7706d778cf07e854 0 0 484\n'
ROW2 = '2 12.100 0011223344556677 8899aabbccddeeff -2147483648 2147483647 484\n'
END = "# the end at 13.000 ms: the game's data e1767b280c7678e4\n"
LOG = HEADER + ROW1 + ROW2 + END
SIZE = 0x00878360 - 0x00500000


class TraceComparison(unittest.TestCase):
    def compare(self, a, b, *options):
        def capture(path, mode='r', **kw):
            data = {'a': a, 'b': b}[path]
            return io.BytesIO(data) if mode == 'rb' else io.StringIO(data)

        out = io.StringIO()
        args = ['trace_compare.py', 'a', 'b', '--symbols', '', *options]
        with patch.object(sys, 'argv', args), patch('builtins.open', capture), \
                redirect_stdout(out), redirect_stderr(out), self.assertRaises(SystemExit) as result:
            trace_compare.main()
        return result.exception.code, out.getvalue()

    def test_complete_logs(self):
        self.assertEqual(self.compare(LOG, LOG)[0], 0)
        single = LOG.replace(' 0050CC58 0050CC5C', '').replace(' 0 0 ', ' ').replace(
            ' -2147483648 2147483647 ', ' ')
        self.assertEqual(self.compare(single, single)[0], 0)

    def test_invalid_logs_never_match_themselves(self):
        for log in ('', HEADER + END, ROW1 + END, HEADER + ROW1, LOG + END, LOG + ROW1,
                    HEADER + ROW1 + ROW1 + END, HEADER + ROW2 + END, LOG.replace('2 12.', '3 12.'),
                    LOG.replace('12.100', '11.000'), LOG.replace('13.000', '12.000'),
                    LOG.replace(' 0 0 484', ''), LOG.replace('2147483647', '2147483648'),
                    LOG.replace('2a12e', ''), LOG.replace('0050CC5C', 'bad'), LOG[:-2]):
            with self.subTest(log=log):
                self.assertEqual(self.compare(log, log)[0], 2)

    def test_different_watch_order(self):
        code, out = self.compare(LOG, LOG.replace('0050CC58 0050CC5C', '0050CC5C 0050CC58'))
        self.assertEqual(code, 1)
        self.assertIn('watched addresses differ', out)

    def test_first_difference_per_column(self):
        other = LOG.replace('12.000', '12.010').replace('484', '485').replace(
            '00112233', 'aabbccdd').replace('8899aabb', '00112233')
        code, out = self.compare(LOG, other)
        self.assertEqual(code, 1)
        self.assertIn('they part at frame 1', out)
        for column, frame in [('time', 1), ('picture', 2), ('data', 2), ('watched', 1)]:
            self.assertRegex(out, rf'{column}\s+from frame {frame}:')

    def test_different_counts_and_end_records(self):
        for other in (HEADER + ROW1 + END, LOG.replace('13.000', '14.000'),
                      LOG.replace('e1767b28', '00000000')):
            self.assertEqual(self.compare(LOG, other)[0], 1)

    def test_invalid_dump_lengths(self):
        for n in (0, 3, SIZE - 4, SIZE - 1, SIZE + 1):
            with self.subTest(n=n):
                self.assertEqual(self.compare(bytes(n), bytes(n), '--dumps')[0], 2)

    def test_equal_dumps_and_last_byte(self):
        zero = bytes(SIZE)
        self.assertEqual(self.compare(zero, zero, '--dumps')[0], 0)
        code, out = self.compare(zero, zero[:-1] + b'\x01', '--dumps')
        self.assertEqual(code, 1)
        self.assertIn('0087835C', out)
        self.assertIn('00000000>01000000', out)

    def test_uniform_delta_is_not_proof_of_heap_relocation(self):
        a, b = (struct.pack('<f', v) * 8 + bytes(SIZE - 32) for v in (1.0, 2.0))
        code, out = self.compare(a, b, '--dumps')
        self.assertEqual(code, 1)
        self.assertIn('8 dwords differ', out)
        self.assertIn('00500000', out)


if __name__ == '__main__':
    unittest.main()
