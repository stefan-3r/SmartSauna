# Env d1mini32_display: LVGL-Assembler (Helium/NEON, nur ARM) nicht übersetzen. Der Assembler-Aufruf kennt die IDF-Include-Pfade
# nicht ("esp_attr.h: No such file"); die Dateien sind auf dem ESP32 ohnehin leer (#if __ARM_FEATURE_...).
Import("env")


def skip_asm(node):
    p = node.get_path().replace("\\", "/")
    return None if "/lvgl/" in p and p.endswith(".S") else node


env.AddBuildMiddleware(skip_asm, "*.S")
