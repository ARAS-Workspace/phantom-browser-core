#!/usr/bin/env python3
# Copyright 2026 The Chromium Authors
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Writes the manifest.json of a built-in extension.

The component loader reads it from the directory of the extension. The manifest
of the release is the source: the public key, which gives a component extension
its id, is added here, and __MSG_name__ is replaced with the English message,
since the loader does not localize manifests. --remove-permission drops a
permission.
"""

import argparse
import json
import re


def localize(value, messages):
    if isinstance(value, dict):
        return {k: localize(v, messages) for k, v in value.items()}
    if isinstance(value, list):
        return [localize(v, messages) for v in value]
    if isinstance(value, str):
        match = re.fullmatch(r'__MSG_(\w+)__', value)
        if match:
            return messages[match.group(1)]['message']
    return value


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--manifest', required=True)
    parser.add_argument('--messages', required=True)
    parser.add_argument('--key', required=True)
    parser.add_argument('--remove-permission', action='append', default=[])
    parser.add_argument('--output', required=True)
    args = parser.parse_args()

    with open(args.manifest, encoding='utf-8') as f:
        manifest = json.load(f)
    with open(args.messages, encoding='utf-8') as f:
        messages = json.load(f)

    manifest = localize(manifest, messages)
    manifest['key'] = args.key
    for permission in args.remove_permission:
        manifest['permissions'].remove(permission)
    with open(args.output, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(manifest, f, indent=2, sort_keys=True)
        f.write('\n')


if __name__ == '__main__':
    main()
