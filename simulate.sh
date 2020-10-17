#!/bin/bash

NUM_TO_EXEC=10

for (( i = 0; i < NUM_TO_EXEC; i++ )); do
    ./controller 127.0.0.1 1234 test
done