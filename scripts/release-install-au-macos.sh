rm -rf build/HarmonicDelay_artefacts/*/Standalone/HarmonicDelay.app/Contents/PlugIns/HarmonicDelay.appex
rm -rf build/HarmonicDelay_artefacts/Debug/AU/HarmonicDelay.component

cp -r build/HarmonicDelay_artefacts/Release/AU/HarmonicDelay.component ~/Library/Audio/Plug-Ins/Components/
killall -9 AudioComponentRegistrar
auval -l | fgrep HarmonicDelay