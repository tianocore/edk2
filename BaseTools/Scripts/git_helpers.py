## @file
#  Shared git helper functions between scripts in this directory
#
#  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
#  Copyright (c) Microsoft Corporation.<BR>
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
#

import sys

try:
    import git
except ImportError:
    print('Unable to load "gitpython" module - please install and try again.')
    sys.exit(1)

def get_commit_modifications(repo, refspec):
    """Returns the Stats object for the commit specified in 'refspec'."""
    try:
        commit = repo.commit(refspec)
    except (git.BadName, ValueError):
        print(f'Refspec "{refspec}" not found.')
        return {}

    return commit.stats

def get_modified_files(repo, refspec):
    """Returns a list of the files modified by the commit specified in 'refspec'."""

    modifications = get_commit_modifications(repo, refspec)

    if modifications:
        if modifications.files:
            return list(modifications.files.keys())
        else:
            print(f'No files modified by refspec "{refspec}"')

    return {}

def locate_repo():
    """Opens a Repo object for the current tree, searching upwards in the directory hierarchy."""
    try:
        repo = git.Repo(path='.', search_parent_directories=True)
    except (git.InvalidGitRepositoryError, git.NoSuchPathError):
        print("It doesn't look like we're inside a git repository - aborting.")
        sys.exit(2)
    return repo

def read_git_file (repo, refspec, filename):
    """Read a file from repo at a given refspec"""
    try:
        commit = repo.commit(refspec)
    except (git.BadName, ValueError):
        print(f'Refspec "{refspec}" not found.')
        return {}

    try:
        file_object = commit.tree[filename]
    except KeyError:
        print(f'File "{filename}" not found @ {refspec}')
        return False

    return file_object.data_stream.read().decode('utf-8')
