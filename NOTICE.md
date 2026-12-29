# Third-party notices

## ViPERFX_RE

The implementation in `firmware/target/viper.c` adapts algorithms from [AndroidAudioMods/ViPERFX_RE](https://github.com/AndroidAudioMods/ViPERFX_RE/tree/eb65772bb01ef9040f8be034bd9315460f31394c/src/viper) at commit `eb65772bb01ef9040f8be034bd9315460f31394c`. The port uses RV32 single-precision arithmetic, fixed memory buffers and interleaved stereo PCM. The files under `viper-ref/` are the subset used for comparison tests.

Credit belongs to the ViPERFX_RE contributors. The upstream license is [GNU GPL version 2](viper-ref/LICENSE). The [module license](firmware/target/VIPER-MODULE-LICENSE) is included with the firmware sources. Corresponding build sources for the v8 release are available at the [v8 tag](https://github.com/cheesyserg/blackpearlRE/tree/v8).

## Hardware and firmware

TRN Black Pearl and CS43131 identify the hardware targeted by this independent project. The reconstructed firmware retains device-specific tables, initialization data and the original memory layout. The vendor firmware package and flashing utility are not distributed here.
