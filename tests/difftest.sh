#!/usr/bin/env bash
#
# difftest.sh: run two poryscript binaries over every .pory file in a
# directory tree and report the files where they behave differently.
#
# It is the acceptance test for a new poryscript build: the reference is a
# released binary, the candidate is the new build, and the directory is a
# decomp project's scripts.
#
# Usage:
#   tests/difftest.sh [--ignore-error-text] REFERENCE CANDIDATE DIRECTORY
#                     [-- PORYSCRIPT_FLAGS...]
#
# Every *.pory file under DIRECTORY (recursively, sorted by path) is compiled
# by both binaries with "-i FILE" followed by PORYSCRIPT_FLAGS, which are
# passed to both unchanged. -i, -o, -h, -help and -v are refused there. To
# test other flags, such as -optimize=false, -lm=false or -s NAME=VALUE, run
# the script again with them.
#
# Example, from the root of a pokeemerald checkout, comparing the 3.6.1
# release with a new build:
#   ~/poryscript/tests/difftest.sh tools/poryscript/poryscript \
#       ~/poryscript/poryscript data/ -- \
#       -cc tools/poryscript/command_config.json \
#       -fc tools/poryscript/font_config.json
#
# Working directory: the binaries run in the directory you run this script
# from, and FILE is the path find prints under DIRECTORY as you typed it, as
# when a Makefile runs poryscript. Both matter: poryscript reads
# command_config.json and font_config.json from the working directory unless
# -cc and -fc say otherwise, and line markers in the output contain FILE.
#
# A file matches when the exit status, stdout and stderr of both binaries are
# byte-for-byte identical. --ignore-error-text also counts a file as matching
# when both binaries exited with status 1 (a poryscript error), with the same
# stdout, and only stderr differs. Use it when error messages are known to
# differ, such as operating system error text. Those files are still listed,
# as "stderr only (ignored)".
#
# Output: each binary's -v output, one line per file that did not match,
# naming what differed, then a summary. A temporary directory keeps the
# outputs of every listed file, as
#   diffs/RELATIVE_PATH/{reference,candidate}.{stdout,stderr,status}
# and failed-in-both.txt, the files that failed in both binaries. They match,
# but for a real project that list should be empty. The directory's path is
# printed if anything was kept.
#
# Exit status: 0 if every file matched, 1 if any file differed, 2 if nothing
# could be compared: bad arguments, a binary that does not run, a missing or
# unreadable directory, no .pory files, or no file that compiled in both
# binaries (usually a missing config file).
#
# Notes:
# - This runs on bash 3.2 (the one macOS ships), so it uses no newer features.
# - A binary killed by a signal or crashing has its exit status compared like
#   any other (128+N for signal N), so a crash in one binary is a difference.
#   Binaries run in your working directory, so a crash may leave a core or
#   .stackdump file there.
# - There is no timeout, because stock macOS has no timeout command. If the
#   script stops making progress, press Ctrl-C: it prints the file it was
#   running and where the outputs kept so far are.
# - On Windows, the binaries' paths may be given with or without ".exe".
#   On Git Bash, give DIRECTORY and -cc/-fc as relative paths, as the Makefile
#   does: MSYS rewrites absolute paths for Windows programs, but not paths
#   containing "[", quotes or backticks, so such files would fail in both.
# - Symbolic links inside DIRECTORY are not followed.
# - poryscript 3.6.1 lists the font IDs in its "unknown fontID" error in a
#   random order, so that error can differ from run to run.
# - File names containing a newline are not supported.

usage() {
    printf 'usage: %s [--ignore-error-text] REFERENCE CANDIDATE DIRECTORY [-- PORYSCRIPT_FLAGS...]\n' "$0" >&2
    exit 2
}

# Prints an error message and exits with status 2.
fail() {
    printf '%s: %s\n' "$0" "$1" >&2
    exit 2
}

ignore_error_text=false
if [ "$1" = "--ignore-error-text" ]; then
    ignore_error_text=true
    shift
fi
if [ $# -lt 3 ]; then
    usage
fi
reference=$1
candidate=$2
dir=$3
shift 3
if [ $# -gt 0 ]; then
    if [ "$1" != "--" ]; then
        usage
    fi
    shift
fi
# "$@" now holds the flags passed to both binaries. Refuse the ones that
# would replace the input, send the output elsewhere, or not compile at all,
# in every spelling Go's flag package accepts: -x, --x, -x=V and --x=V.
for flag in "$@"; do
    case $flag in
        -*)
            name=${flag#-}
            name=${name#-}
            case ${name%%=*} in
                i|o|h|help|v) fail "flag not allowed after --: $flag" ;;
            esac
            ;;
    esac
done

for binary in "$reference" "$candidate"; do
    if [ ! -f "$binary" ] || [ ! -x "$binary" ]; then
        fail "not an executable file: $binary"
    fi
done
if [ ! -d "$dir" ]; then
    fail "not a directory: $dir"
fi

# A path without a slash would be looked up in PATH instead of run from here.
case $reference in */*) ;; *) reference=./$reference ;; esac
case $candidate in */*) ;; *) candidate=./$candidate ;; esac
# Remove a trailing slash so file paths do not contain "//", and keep a
# leading "-" from being read as an option.
case $dir in */) dir=${dir%/} ;; esac
case $dir in -*) dir=./$dir ;; esac
if [ -z "$dir" ]; then
    dir=/
fi

if [ "$reference" -ef "$candidate" ]; then
    printf '%s: warning: both binaries are the same file\n' "$0" >&2
fi
# Record what is being compared, and check that both binaries run at all.
for binary in "$reference" "$candidate"; do
    if ! version=$("$binary" -v < /dev/null 2>&1) || [ -z "$version" ]; then
        fail "does not run as poryscript -v: $binary"
    fi
    printf '%s: %s\n' "$binary" "$version"
done

# Scratch files go in $run, and the outputs of files that did not match in
# $diffs, so no path under DIRECTORY can collide with a scratch file.
out=$(mktemp -d "${TMPDIR:-/tmp}/difftest.XXXXXX") || exit 2
run=$out/run
diffs=$out/diffs
failed_list=$out/failed-in-both.txt
mkdir "$run" "$diffs" || exit 2

# Removes the scratch files, and the whole temporary directory if nothing was
# kept in it. Prints its path otherwise.
clean_up() {
    rm -rf "$run"
    rmdir "$diffs" "$out" 2> /dev/null
    if [ -d "$out" ]; then
        printf 'outputs kept in:   %s\n' "$out"
    fi
}

# Runs when the script is interrupted, with the conventional exit status.
interrupted() {
    printf 'interrupted while running %s\n' "$current" >&2
    clean_up >&2
    exit "$1"
}

# -H follows DIRECTORY itself if it is a symbolic link. find's own status is
# checked, so an unreadable subdirectory is not skipped silently.
if ! find -H "$dir" -type f -name '*.pory' > "$run/found.txt"; then
    rm -rf "$out"
    fail "could not read all of $dir"
fi
LC_ALL=C sort "$run/found.txt" > "$run/files.txt"
if [ ! -s "$run/files.txt" ]; then
    rm -rf "$out"
    fail "no .pory files found in $dir"
fi

current=
trap 'interrupted 130' INT
trap 'interrupted 143' TERM
trap 'interrupted 129' HUP

total=0
matched=0
differed=0
ignored=0
succeeded_both=0
failed_both=0

while IFS= read -r file; do
    current=$file
    total=$((total + 1))

    # Both binaries get the same arguments and no stdin. Their outputs go
    # straight to files, so nothing is altered before the comparison.
    "$reference" -i "$file" "$@" < /dev/null > "$run/reference.stdout" 2> "$run/reference.stderr"
    reference_status=$?
    "$candidate" -i "$file" "$@" < /dev/null > "$run/candidate.stdout" 2> "$run/candidate.stderr"
    candidate_status=$?

    if [ $reference_status -eq 0 ] && [ $candidate_status -eq 0 ]; then
        succeeded_both=$((succeeded_both + 1))
    elif [ $reference_status -ne 0 ] && [ $candidate_status -ne 0 ]; then
        failed_both=$((failed_both + 1))
        printf '%s\n' "$file" >> "$failed_list"
    fi

    what=
    if [ $reference_status -ne $candidate_status ]; then
        what="status ($reference_status vs $candidate_status)"
    fi
    if ! cmp -s "$run/reference.stdout" "$run/candidate.stdout"; then
        what="$what${what:+, }stdout"
    fi
    if ! cmp -s "$run/reference.stderr" "$run/candidate.stderr"; then
        what="$what${what:+, }stderr"
    fi

    if [ -z "$what" ]; then
        matched=$((matched + 1))
        continue
    fi
    if [ "$what" = "stderr" ]; then
        if $ignore_error_text && [ $reference_status -eq 1 ]; then
            ignored=$((ignored + 1))
            matched=$((matched + 1))
            printf 'stderr only (ignored): %s\n' "$file"
        else
            differed=$((differed + 1))
            printf 'stderr only: %s\n' "$file"
        fi
    else
        differed=$((differed + 1))
        printf '%s: %s\n' "$what" "$file"
    fi

    # Keep this file's outputs, under its path relative to DIRECTORY.
    kept=$diffs/${file#"$dir"/}
    mkdir -p "$kept"
    printf '%s\n' $reference_status > "$run/reference.status"
    printf '%s\n' $candidate_status > "$run/candidate.status"
    for name in stdout stderr status; do
        mv "$run/reference.$name" "$kept/reference.$name"
        mv "$run/candidate.$name" "$kept/candidate.$name"
    done
done < "$run/files.txt"

echo
echo "files run:         $total"
echo "matched:           $matched"
if $ignore_error_text; then
    echo "  stderr ignored:  $ignored"
fi
echo "differed:          $differed"
echo "succeeded in both: $succeeded_both (included above)"
echo "failed in both:    $failed_both (included above)"
clean_up

if [ $succeeded_both -eq 0 ]; then
    fail "no file compiled in both binaries; check the working directory and -cc/-fc"
fi
if [ $differed -ne 0 ]; then
    exit 1
fi
exit 0
