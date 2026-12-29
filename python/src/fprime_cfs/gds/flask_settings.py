"""F Prime GDS Flask settings showing the cFS time base as calendar time

Point the FP_FLASK_SETTINGS environment variable at this file before starting `fprime-gds`: the GDS
then serves config.js of this directory as its JavaScript configuration.
"""

import os

JS_CONFIGURATION_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "config.js")
