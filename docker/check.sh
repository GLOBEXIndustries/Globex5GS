#!/bin/sh
set -eu

test_distribution() {
    docker compose build base
    docker compose build build
    docker compose run --rm test
}

test_distribution
TAG=focal test_distribution
DIST=fedora test_distribution
DIST=debian test_distribution
