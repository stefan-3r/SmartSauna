# PlatformIO extra_script: Project Task "OTA (HTTP)" (pioarduino: <env> -> Custom). Baut zuerst, dann fw.py ota.
# Host aus SAUNA_HOST (Umgebung oder firmware/.env.local), Zugangsdaten liest fw.py aus include/secrets.h.
Import("env")

# Nur dieses Env: d1mini32_tx/_adc/ota erben extra_scripts, sollen aber keinen OTA-Knopf bekommen
# (Sendetest nur bewusst per fw.py, siehe SAFETY.md).
if env["PIOENV"] == "d1mini32_dev":
    env.AddCustomTarget(
        name="ota_http",
        dependencies="$BUILD_DIR/${PROGNAME}.bin",   # äußerer Lauf baut, deshalb --skip-build (kein verschachteltes pio run)
        actions=['"$PYTHONEXE" -I "$PROJECT_DIR/scripts/fw.py" ota --env $PIOENV --skip-build'],
        title="OTA (HTTP)",
        description="Bauen und per HTTP-OTA aufspielen (fw.py ota)",
        always_build=True,
    )
