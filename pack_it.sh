#!/bin/bash
set -e

ARCHIVE="xmervaj00.zip"

# pack files and dirs
zip -r "$ARCHIVE" ./include ./src ./Makefile ./rozdeleni ./dokumentace.pdf ./rozsireni 
