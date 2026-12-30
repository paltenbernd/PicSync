# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Peter Altenbernd
#
# Checks that every translation of the app loads for its phone language.

TARGET = tst_translations
include(../tests.pri)
SOURCES += tst_translations.cpp

TRANSLATIONS = $$files($$PWD/../../src/app/translations/picsync_*.ts)
CONFIG += lrelease embed_translations
QM_FILES_RESOURCE_PREFIX = /i18n
