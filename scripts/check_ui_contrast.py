#!/usr/bin/env python3
"""Check selected source color pairs, not rendered pixels or whole-app accessibility."""
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
main = (root / 'qml/Main.qml').read_text()
button = (root / 'qml/FocusButton.qml').read_text()
theme = (root / 'src/app/ui_theme.h').read_text()

def match(pattern, source):
    result = re.search(pattern, source, re.S)
    if result is None:
        raise AssertionError('Expected theme definition missing: ' + pattern)
    return result.group(1)

def palette(role):
    return match(r'QPalette::' + role + r', QColor\("(#[0-9A-Fa-f]{6})"\)', theme)

def luminance(value):
    channels = [int(value[i:i+2], 16) / 255 for i in (1, 3, 5)]
    linear = [c/12.92 if c <= 0.04045 else ((c+0.055)/1.055)**2.4 for c in channels]
    return sum(c*w for c, w in zip(linear, [0.2126, 0.7152, 0.0722]))

def ratio(a, b):
    low, high = sorted([luminance(a), luminance(b)])
    return (high+0.05)/(low+0.05)

panel = match(r'objectName: "focusPanel".*?\bcolor: "(#[0-9A-Fa-f]{6})"', main)
digits = match(r'objectName: "timerDigits"[^\n]*\bcolor: "(#[0-9A-Fa-f]{6})"', main)
primary_text = match(r'contentItem: Text.*?control\.primary \? "(#[0-9A-Fa-f]{6})"', button)
primary_bg = match(r'color: !control\.enabled.*?control\.primary \? \(control\.down.*?: "(#[0-9A-Fa-f]{6})"\)', button)
pairs = [
    ('timer digits', digits, panel),
    ('primary action', primary_text, primary_bg),
    ('input text', palette('Text'), palette('Base')),
    ('input placeholder', palette('PlaceholderText'), palette('Base')),
    ('standard control text', palette('ButtonText'), palette('Button')),
]
results = []
for name, foreground, background in pairs:
    value = ratio(foreground, background)
    assert value >= 4.5, (name, value)
    results.append({'pair': name, 'foreground': foreground, 'background': background,
                    'contrast_ratio': round(value, 3), 'threshold': 4.5})
print(json.dumps({'scope': 'selected source color pairs; no rendered-pixel verification',
                  'passed_pairs': len(results), 'results': results}, indent=2))
