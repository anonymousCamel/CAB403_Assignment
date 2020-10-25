#!/bin/bash

NUM_TO_EXEC=20

for (( i = 0; i < NUM_TO_EXEC; i++ )); do
    ./controller 127.0.0.1 5555 test2
done
