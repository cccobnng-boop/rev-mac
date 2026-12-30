# AETHER 0.2.0 - Spatial Field Processor

## 빌드 (CMake 3.22+, Git, C++17 컴파일러)
Windows는 Visual Studio 2022의 "C++를 사용한 데스크톱 개발", macOS는 Xcode 도구가 필요합니다.

    cmake -B build
    cmake --build build --config Release

결과물: `build/Aether_artefacts/Release/VST3/AETHER.vst3`
(단일 구성 빌드 도구는 configure 시 `-DCMAKE_BUILD_TYPE=Release` 추가)

설치: Windows `C:\Program Files\Common Files\VST3`, macOS `~/Library/Audio/Plug-Ins/VST3`

## 보컬 시작점
SPACE 45, DENSITY 70, MOTION 25, WIDTH 70, DISTANCE 15, CHARACTER 45, SHAPE 60, MIX 22
센드 트랙에서는 MIX 100, DISTANCE는 원하는 깊이로 설정하세요.

JUCE는 별도 라이선스가 있으므로 배포 전에 확인하세요.
