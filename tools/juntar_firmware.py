"""
Roda sozinho no fim de cada compilacao (extra_scripts no platformio.ini).

Junta bootloader + tabela de particoes + programa em um arquivo so,
.pio/build/cyd/firmware.merged.bin, que o simulador Wokwi usa. So com o
firmware.bin ele nao saberia que mudamos a divisao da memoria (huge_app.csv).
"""
Import("env")


def juntar(source, target, env):
    pasta = env.subst("$BUILD_DIR")
    partes = []
    for endereco, arquivo in env.get("FLASH_EXTRA_IMAGES", []):
        partes += [env.subst(str(endereco)), '"%s"' % env.subst(str(arquivo))]
    partes += [env.subst("$ESP32_APP_OFFSET"), '"%s/firmware.bin"' % pasta]
    return env.Execute(
        '"$PYTHONEXE" "%s" --chip esp32 merge_bin -o "%s/firmware.merged.bin" --flash_size 4MB %s'
        % (env.subst("$UPLOADER") if env.subst("$UPLOADER").endswith(".py") else env.subst("$OBJCOPY"),
           pasta, " ".join(partes))
    )


env.AddPostAction("$BUILD_DIR/firmware.bin", juntar)
