#!/bin/sh
set -eu
wine=${1:?usage: check-packaged-library.sh /path/to/wine /absolute/loader-fixture-directory}
dir=${2:?usage: check-packaged-library.sh /path/to/wine /absolute/loader-fixture-directory}
paths=$(printf '%s' "$dir" | sed 's|/|\\|g')
# Invalid/missing frameworks and unrelated PATH entries confer no authority.
for variant in publisher version architecture framework malformed; do
    WINEPATH="Z:$paths\unrelated;Z:$paths\invalid-$variant;Z:$paths\nested" \
        "$wine" "$dir/packaged_library.exe" missing
done
# A valid dependency after rejected candidates must win. The nested dependency
# points back at its parent, exercising bounded cycle handling as well.
WINEPATH="Z:$paths\invalid-publisher;Z:$paths\unrelated;Z:$paths\framework;Z:$paths\nested" \
    "$wine" "$dir/packaged_library.exe"
