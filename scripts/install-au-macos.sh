rm -rf build/HarmonicDelay_artefacts/Debug/Standalone/HarmonicDelay.app/Contents/PlugIns/HarmonicDelay.appex
cp -r build/HarmonicDelay_artefacts/Debug/AU/HarmonicDelay.component ~/Library/Audio/Plug-Ins/Components/
killall -9 AudioComponentRegistrar
auval -l | fgrep HarmonicDelay