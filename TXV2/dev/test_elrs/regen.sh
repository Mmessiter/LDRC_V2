#!/bin/bash
# the chatty twin, made afresh from test_elrs.py (the only one that passes: the driver's log lines are checked)
cd "$(dirname "$0")" && sed "s/'-DELRS_TEST', /'-DELRS_TEST', '-DELRS_TEST_CHATTY', /" test_elrs.py > test_elrs_chatty.py && grep -c "ELRS_TEST_CHATTY'" test_elrs_chatty.py
