r"""Compares the output of a test with the committed one (targets.py, "tests").

    python -I tools\\check_output.py <expected> <actual>

Prints the lines that differ; exit code 1 when there are any. Line ends are not compared.
"""
import difflib
import sys


def lines(path):
    with open(path, encoding='latin-1') as f:
        return f.read().splitlines()


def main():
    expected, actual = sys.argv[1:3]
    diff = list(difflib.unified_diff(lines(expected), lines(actual), expected, actual, n=0,
                                     lineterm=''))
    for line in diff:
        print(line)
    sys.exit(1 if diff else 0)


main()
