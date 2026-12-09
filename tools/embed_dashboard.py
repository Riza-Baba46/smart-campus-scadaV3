"""Synchronize the canonical dashboard with the ESP32 PROGMEM header."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
html = (root / 'dashboard.html').read_text(encoding='utf-8')
assert ')CAMPUS_HTML"' not in html
(root / 'SmartCampusLocal' / 'dashboard.h').write_text('#pragma once\n#include <Arduino.h>\nstatic const char DASHBOARD_HTML[] PROGMEM = R"CAMPUS_HTML(' + html + ')CAMPUS_HTML";\n', encoding='utf-8')
