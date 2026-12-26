## @file
#  Scores complexity of functions within files modified by a given commit,
#  or in a specified file in the filesystem.
#
#  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
#  Copyright (c) Microsoft Corporation.<BR>
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
#
"""Module analyzing complexity of code in specified file or commit."""

import argparse
import os.path
import sys

try:
    import git
except ImportError:
    print('Unable to load "gitpython" module - please install and try again.')
    sys.exit(1)

import git_helpers

try:
    from lizard import FileAnalyzer, get_extensions
    from lizard_ext.lizardcognitive import LizardExtension as Cognitive
except ImportError:
    print('Unable to load "lizard" module - please install and try again.')
    sys.exit(1)

CHECKFILES = ['.c', '.h', '.py', '.rs']

def get_source_buf (repo: git.Repo, commit: str or None, filepath: str):
    """Return a buffer of source code to analyze, based on command line."""
    if not commit:
        print(f'Reading "{filepath}" from filesystem')
        try:
            with open(filepath, encoding='utf-8') as f:
                buf = f.read()
        except OSError as error:
            print(error, file=sys.stderr)
            sys.exit(1)

    else:
        print(f'Reading "{filepath}" @ {commit}')
        buf = git_helpers.read_git_file(repo, commit, filepath)

    return buf

def analyze_source_buf (buf: str, filename: str):
    """Analyze a source buffer using lizard with the Cognitive extension.

    Return a Lizard FileInformation object.
    """
    result = FileAnalyzer(get_extensions([Cognitive()])).analyze_source_code(filename, buf)

    return result

if __name__ == '__main__':
    PARSER = argparse.ArgumentParser(
        description='Checks code complexity changes caused by a given commit')
    PARSER.add_argument('commit',
                        nargs='?',
                        action="store",
                        help='git revision to examine (default: read from filesystem)')
    PARSER.add_argument('-f', '--file',
                        help='File to examine')

    ARGS = PARSER.parse_args()

    if not ARGS.commit and not ARGS.file:
        PARSER.print_help()
        sys.exit(1)

    REPO = git_helpers.locate_repo()
    if ARGS.file:
        FILES=[ARGS.file.replace(os.sep, '/') if ARGS.commit else ARGS.file]
    else:
        FILES = git_helpers.get_modified_files(REPO, ARGS.commit)
        if not FILES:
            sys.exit(1)

    for FILE in FILES:
        if not os.path.splitext(FILE)[1] in CHECKFILES:
            print('Skipping "' + FILE + '" (analysis for file type not enabled)')
            continue

        source_buf = get_source_buf (REPO, ARGS.commit, FILE)

        if not source_buf:
            if ARGS.file and ARGS.commit:
                # Specific file and refspec specified, but file not in that commit
                sys.exit(1)
            else:
                # No source for file at refspec (i.e. deletion or mode change)
                continue

        ANALYSIS = analyze_source_buf(source_buf, FILE)

        if not ANALYSIS.function_list:
            print('  no functions found!')
            continue

        print(' CycC  CogC  Lines  Tokens  Name')
        FUNCTIONS = ANALYSIS.function_list
        for function in FUNCTIONS:
            print(f" {function.cyclomatic_complexity:>4}",
                  f" {function.cognitive_complexity:>4}",
                  f" {function.nloc:>5}",
                  f" {function.token_count:>6}",
                  f" {function.name:<}")
