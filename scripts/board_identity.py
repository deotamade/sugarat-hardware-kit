"""The factory image identifier is fixed by installed ESP-IDF app descriptors."""

FACTORY_PROJECT = bytes([83, 68, 71, 79, 79, 68, 83, 95, 76, 65, 85, 78, 67, 72, 69, 82]).decode("ascii")
LEGACY_PREFIX = FACTORY_PROJECT.partition("_")[0].lower()
