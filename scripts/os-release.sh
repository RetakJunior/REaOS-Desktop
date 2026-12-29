#!/bin/sh
# SPDX-FileCopyrightText: 2026 RasifoX
# SPDX-License-Identifier: EUPL-1.2
# /etc/os-release for the REaOS images, with the version gen_ksyms.sh sets.
here=$(dirname "$0")
v=$(grep 'reaos_version\[\]' "$here/gen_ksyms.sh" | cut -d'"' -f3 | tr -d '\\')
printf 'NAME="REaOS"\n'
printf 'PRETTY_NAME="REaOS %s"\n' "$v"
printf 'ID=reaos\n'
printf 'VERSION_ID="%s"\n' "$v"
printf 'HOME_URL="https://github.com/RetakJunior/REaOS-Desktop"\n'
printf 'BUG_REPORT_URL="https://github.com/RetakJunior/REaOS-Desktop/issues"\n'
