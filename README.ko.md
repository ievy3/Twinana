<p align="center"><a href="README.md">English</a> · <strong>한국어</strong></p>

<h1 align="center"><img src="packaging/banner/twinana-banner.svg" width="100%" alt="Twinana, BananaOS용 비공식 Twitch 앱"></h1>

<p align="center">
  <a href="https://github.com/ievy3/Twinana/releases/latest"><img src="https://img.shields.io/github/v/release/ievy3/Twinana?label=release&amp;labelColor=3e2a70&amp;color=facc3c" alt="최신 릴리스"></a>
  <a href="https://github.com/ievy3/Twinana/releases"><img src="https://img.shields.io/github/downloads/ievy3/Twinana/total?label=downloads&amp;labelColor=3e2a70&amp;color=facc3c" alt="GitHub 다운로드 수"></a>
  <a href="https://github.com/Bananalinux/BananaLinux"><img src="https://img.shields.io/badge/BananaOS-0.7.0%2B-facc3c?labelColor=3e2a70" alt="BananaOS 0.7.0 이상"></a>
  <a href="#시험한-기기"><img src="https://img.shields.io/badge/for-RG%20DS%20%C2%B7%20RG%20DS%20Plus-facc3c?labelColor=3e2a70" alt="RG DS와 RG DS Plus용"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-facc3c?labelColor=3e2a70" alt="라이선스: GPL 3.0 또는 그 이후 버전"></a>
</p>

<p align="center"><strong>RG DS와 RG DS Plus에서 Twitch 방송을 보세요.</strong><br>BananaOS용 비공식 앱입니다. 위 화면에는 방송이, 아래 화면에는 채널 목록과 실시간 채팅이 나옵니다.</p>

<p align="center"><a href="https://github.com/ievy3/Twinana/releases/latest"><strong>다운로드</strong></a> · <a href="#설치">설치</a> · <a href="docs/guide.md">사용 설명서(영어)</a> · <a href="docs/build.md">빌드(영어)</a></p>

<p align="center">
  <a href="docs/img/watch.png"><img src="docs/img/watch.png" width="48%" alt="시청 화면: 위에는 방송, 아래에는 이모티콘이 나오는 실시간 채팅"></a>
  <a href="docs/img/choose.png"><img src="docs/img/choose.png" width="48%" alt="채널 고르기: 위에는 고른 채널의 미리보기, 아래에는 방송 중인 채널 목록"></a>
</p>

<p align="center"><sub>왼쪽은 방송을 보는 화면, 오른쪽은 채널을 고르는 화면입니다. 그림 속 채널, 게임, 채팅은 모두 지어낸 것입니다.</sub></p>

<details><summary>설정과 라이트 테마</summary>

<p align="center">
  <a href="docs/img/settings.png"><img src="docs/img/settings.png" width="48%" alt="아래 화면의 설정"></a>
  <a href="docs/img/light.png"><img src="docs/img/light.png" width="48%" alt="라이트 테마의 채팅"></a>
</p>
</details>

Twinana는 처음부터 RG DS와 RG DS Plus에서 Twitch 방송을 보려고 만든 BananaOS용 앱입니다. 화면 구성은 위아래 두 화면에 맞췄고, 버튼으로도 터치로도 조작할 수 있습니다. 두 기기 모두 같은 파일을 받으면 됩니다.

## 기능

**방송 보기**

- **두 기기 모두 720p로 끊김 없이 봅니다.** 720p 60프레임 생방송을 기기마다 5분씩 재생하는 동안 한 번도 버퍼링이 걸리지 않았습니다. RG DS에서는 자동 화질이 480p까지라서 720p를 직접 골라야 합니다.
- **계정이 없어도** 인기 방송과 카테고리를 둘러보고, 즐겨찾기를 쓰고, 채팅을 볼 수 있습니다.
- **L과 R**을 누르면 이전 방송이나 다음 방송으로 넘어갑니다.
- 앱이 켜져 있는 동안 **즐겨찾기 채널이 방송을 시작하면 알려 줍니다.** 최근 시청한 채널 목록과 취침 타이머도 있습니다.

**채팅과 로그인**

- **방송 아래에 실시간 채팅이 나옵니다.** Twitch, 7TV, BetterTTV, FrankerFaceZ 이모티콘은 정지 그림으로 보여 줍니다.
- **휴대폰에서 코드를 입력해 로그인하면** 채팅을 쓰고, 팔로우한 채널을 보고, 이름 앞부분만으로 검색할 수 있습니다. 기기에는 비밀번호를 입력하지 않습니다.
- **화면 키보드는 18개 언어**를 지원합니다.

**기기에 맞춘 기능**

- **10개 언어**를 지원합니다. 영어, 독일어, 스페인어, 핀란드어, 이탈리아어, 브라질 포르투갈어, 러시아어, 중국어 간체와 번체, 한국어입니다. 앱은 기기에 설정된 언어로 시작합니다. BananaOS에는 아직 한국어가 없으니, 한국어로 쓰려면 앱의 **Settings > 🌐 Language**에서 **한국어**를 고르세요.
- **음량과 밝기**를 바꾸면 위 화면에 몇 %인지 나옵니다. 두 화면의 밝기는 설정에서 따로 조절할 수 있습니다.
- **라이트·다크 테마**와 메뉴 효과음이 있습니다. 효과음 음량은 따로 조절합니다.
- **방송에 쓸 메모리를 늘립니다(RG DS Plus).** 앱을 켤 때 BananaOS 홈 메뉴에서 더는 쓰지 않는 메모리를 돌려받습니다. 처음 시험했을 때 홈 메뉴가 쓰던 메모리가 320MB에서 150MB로 줄었습니다. 이 기능은 BananaOS 0.7.0, 0.8.0, 0.8.1에서만 작동하고, 설정에서 끌 수 있습니다.
- **앱 안에서 업데이트합니다.** 설정 > 앱 정보와 업데이트에 있습니다.

## 설치

BananaOS 0.7.0 이상, Wi-Fi, 카드의 빈 공간 약 40MB가 필요합니다.

**BananaOS 스토어:** 아직 등록되지 않았습니다. 등록되면 스토어에서 골라 설치할 수 있고, 홈 메뉴의 **Apps**에 나타납니다.

**직접 넣기:** 아래 순서대로 하면 홈 메뉴의 **Ports**에 나타납니다.

1. [최신 릴리스](https://github.com/ievy3/Twinana/releases/latest)에서 `Twinana-<버전>-aarch64.zip`을 받아 압축을 풉니다.
2. `Twinana.sh`, `Twinana` 폴더, `media` 폴더를 SD 카드의 `roms/ports/`에 그대로 복사합니다. BananaOS의 파일 공유(**Settings > Network**)를 켜고 Wi-Fi로 복사하거나, 카드 리더를 씁니다. `media` 폴더가 이미 있으면 그대로 두고, `media/box/Twinana.png`만 그 안의 `box` 폴더에 넣으세요.
3. 기기의 **Ports** 목록에서 **Twinana**를 엽니다. 보이지 않으면 기기를 다시 시작하세요.

[네트워크로 설치하기](docs/guide.md#install-over-the-network)와 [업데이트, 옮기기, 삭제](docs/guide.md#update-move-or-remove)는 사용 설명서(영어)에 있습니다.

## 버튼

| 버튼 | 목록에서 | 방송을 보는 동안 |
|---|---|---|
| A | 시청하거나 열기 | 일시정지하거나 생방송으로 돌아가기 |
| B | 뒤로 | 목록으로 돌아가기 |
| X | 즐겨찾기에 추가하거나 삭제 | 같음 |
| Y | 방송 언어 바꾸기 | 화질과 취침 타이머 |
| L / R | 탭 이동 | 이전 방송, 다음 방송 |
| Start | 새로고침 | 채팅 쓰기(로그인했을 때) |
| F + 음량 | 밝기 | 밝기 |
| F + Start | 종료 | 종료 |

아래 화면은 터치로도 조작할 수 있고, 끌어서 위아래로 넘길 수 있습니다. [모든 버튼(영어)](docs/guide.md#buttons)

## 시험한 기기

BananaOS 0.8.1을 쓰는 **RG DS**와 **RG DS Plus**입니다. 두 기기 모두 목록, 480p와 720p 방송 재생, 채팅 보기가 잘 작동했습니다.

Twinana는 새로 나온 앱입니다. 시험은 스크립트로 한 번에 최대 5분까지 했습니다. 소리, 터치, 장시간 재생, 배터리 사용량, 덮개를 닫았을 때의 동작, GitHub에서 업데이트하기, 실제 Twitch에 채팅 쓰기는 아직 사람이 직접 확인하지 못했습니다. [확인한 항목 전체(영어)](docs/build.md#what-has-been-checked)

**문제가 생기면** [이슈](https://github.com/ievy3/Twinana/issues)에 기기 이름과 BananaOS 버전을 적어 주세요. 카드의 `home/.config/twinana`에 있는 `log.txt`, `launcher.txt`, `crash.log`를 함께 올려 주시면 도움이 됩니다. 이 기록에는 시청한 채널과, 방송을 시작한 즐겨찾기·팔로우 채널의 이름이 들어 있습니다. 같은 폴더의 **`account.conf`는 절대 올리지 마세요.** 로그인 정보가 들어 있습니다.

## 알아 두세요

- **화질:** 자동은 화면이 640×480인 RG DS에서 최대 480p, RG DS Plus에서 최대 720p 30프레임입니다. 원본 화질만 내보내는 채널은 원본으로 재생합니다. 방송을 보면서 Y를 누르면 직접 고를 수 있습니다. BananaOS에는 영상 가속이 없어서 720p보다 높으면 끊길 수 있습니다.
- **광고:** Twitch가 방송에 넣은 광고는 그대로 나옵니다.
- **비공식:** Twitch 웹사이트가 쓰는 주소로 방송을 엽니다. Twitch가 주소를 바꾸면 재생이 안 될 수 있고, Twitch 약관이 이 방식을 허용한다는 보장은 없습니다.
- **로그인 정보는 카드에 암호화되지 않은 채 저장됩니다.** 카드를 남에게 주기 전에 로그아웃하고 `home/.config/twinana` 폴더를 지우세요. 시청한 채널 기록도 이 폴더에 있습니다.

## 라이선스와 크레딧

[Noctil Patchworks (@ievy3)](https://github.com/ievy3)가 만들었습니다. [GNU 일반 공중 사용 허가서(GPL)](LICENSE) 버전 3 또는 그 이후 버전을 따르는 자유 소프트웨어이며, 어떤 보증도 하지 않습니다.

FFmpeg(LGPL 2.1), [banana-os-app-dev-guide](https://github.com/tonywei92/banana-os-app-dev-guide)의 기기용 코드(MIT), [Peel 3DS](https://github.com/ievy3/Peel)용으로 처음 만들어 이 앱에 함께 넣은 메모리 회수 프로그램 `menutrim`(GPL 3.0 또는 그 이후 버전), stb_image, QR Code generator, Noto와 DejaVu 글꼴, ICU에서 만든 단어 목록을 씁니다. 각각의 라이선스는 그대로 유지됩니다. [전체 목록(영어)](packaging/licenses/THIRD-PARTY.txt)

Twinana는 Twitch가 만들지 않았으며 Twitch와 관계가 없습니다.
