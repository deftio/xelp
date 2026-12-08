#!/bin/bash
# crossbuild.sh -- build and run the xelp cross-compilation Docker container
#
# Usage:
#   bash tools/crossbuild.sh              # build image + run report
#   bash tools/crossbuild.sh --build      # only rebuild the Docker image
#   bash tools/crossbuild.sh --run        # only run (image must exist)
#   bash tools/crossbuild.sh --image      # make sure the image for this Dockerfile
#                                         # exists and is :latest; no report
#
# XELP_SRC_DIR=<dir> measures another copy of src/ (for example an older
# release checked out with git worktree) with this checkout's tools.
#
# Run from the repository root directory.

set -e

IMAGE_NAME="xelp-crossbuild"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
# The image is tagged with a hash of its Dockerfile, so a changed Dockerfile
# means a new image and an unchanged one is reused.  :latest points at it for
# the other tools (symcheck, linksize, sdk-examples).
DF_HASH="$( (shasum -a 256 2>/dev/null || sha256sum) < "$SCRIPT_DIR/Dockerfile.crossbuild" | cut -c1-12)"
IMAGE_TAG="$IMAGE_NAME:$DF_HASH"

do_build() {
    echo "Building Docker image '$IMAGE_NAME' (linux/amd64)..."
    docker build --platform linux/amd64 \
        -t "$IMAGE_TAG" -t "$IMAGE_NAME:latest" -f "$SCRIPT_DIR/Dockerfile.crossbuild" "$SCRIPT_DIR"
    echo "Image built successfully: $IMAGE_TAG"
}

do_run() {
    echo "Running cross-compilation report..."
    mkdir -p "$REPO_ROOT/build"
    docker run --rm --platform linux/amd64 \
        -v "${XELP_SRC_DIR:-$REPO_ROOT/src}:/xelp/src:ro" \
        -v "$SCRIPT_DIR/compactbuilds-docker.sh:/xelp/tools/compactbuilds-docker.sh:ro" \
        -v "$SCRIPT_DIR/extract_size.py:/xelp/tools/extract_size.py:ro" \
        -v "$REPO_ROOT/build:/xelp/build" \
        "$IMAGE_TAG"
    if [ -f "$REPO_ROOT/build/sizes.csv" ]; then
        echo ""
        echo "Size data written to build/sizes.csv"
        python3 "$SCRIPT_DIR/size_tables.py" "$REPO_ROOT/build/sizes.csv"
        echo "Run 'bash tools/update_sizes.sh' to update docs."
    fi
}

case "${1:-}" in
    --build)
        do_build
        ;;
    --image)
        if docker image inspect "$IMAGE_TAG" >/dev/null 2>&1; then
            docker tag "$IMAGE_TAG" "$IMAGE_NAME:latest"
        else
            do_build
        fi
        ;;
    --run)
        docker image inspect "$IMAGE_TAG" >/dev/null 2>&1 || do_build
        do_run
        ;;
    *)
        # Build only when the image for this Dockerfile is missing
        if ! docker image inspect "$IMAGE_TAG" >/dev/null 2>&1; then
            do_build
        else
            docker tag "$IMAGE_TAG" "$IMAGE_NAME:latest"
            echo "Image '$IMAGE_TAG' exists (use --build to rebuild)."
        fi
        do_run
        ;;
esac
