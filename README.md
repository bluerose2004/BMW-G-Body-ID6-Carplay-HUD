# BMW G바디 ID6 카플레이 HUD (CPA_own v4.5)

**한국어** · [English](README.en.md)

아이폰 카플레이의 길 안내(티맵 등)를 BMW 순정 앞유리 HUD에 그림으로 보여 주는 개인 프로젝트입니다.

![미니맵 모드, 단속 카메라가 다가올 때](docs/images/minimap-highway.png)

*도로 배경은 가상 그림입니다. 이 문서의 HUD 화면은 프로그램이 그린 예시이고, 지도와 지명은 지어낸 것입니다.*

**[시뮬레이터에서 미리 보기](https://claude.ai/artifact/N3orWunukXBsxB4qgvRgpy)** · [주요 기능](#주요-기능) · [처음 설치하기](#처음-설치하기) · [이전 버전으로 되돌리기](#이전-버전으로-되돌리기) · [삭제하기](#삭제하기) · [자세한 설치 안내](docs/install/INSTALL.md) · [변경 내용](CHANGELOG.md) · [출처와 라이선스](NOTICE)

> **v4.4를 쓰고 있다면 v4.5로 업데이트하세요.** v4.4는 시동을 걸고 30초 안에 꺼지면 기어 단수, 후진 보조 화면, 속도처럼 차 정보로 그리는 것들이 사라지고 다시 나오지 않았습니다. v4.5는 스스로 다시 켭니다.

## 주요 기능

### 세 가지 안내 화면

일반, AR, 미니맵 모드를 경로 안내와 안심주행에 따로 고를 수 있습니다. 차선, 도로명, 노래 제목, 남은 시간과 거리도 함께 나옵니다.

<img src="docs/images/feature-modes.png" width="720" alt="일반, AR, 미니맵 모드와 안심주행 화면">

### 미니맵

계속 지도로 볼 수도 있고, 평소에는 일반이나 AR 화면을 쓰다가 회전 150m 전이나 도착 300m 전부터만 지도로 바뀌게 할 수도 있습니다.

<img src="docs/images/feature-minimap.png" width="720" alt="회전, 단속 카메라, 고속도로 출구, 목적지 도착 때의 미니맵">

### 도로 모양을 그대로

<img src="docs/images/feature-roads.png" width="720" alt="고가도로, 지하차도, 터널, 인터체인지 출구, 톨게이트, 고가 옆길">

### 단속과 과속 경고

<img src="docs/images/feature-cameras.png" width="720" alt="단속 카메라, 과속주의, 구간단속 화면">

### 스포츠 게이지와 주차

<img src="docs/images/feature-drive.png" width="720" alt="스포츠, 스포츠 플러스, 후진, 앞으로 주차 화면">

### 메뉴에서 관리

처음 설치한 다음부터는 USB 업데이트, 이전 버전으로 되돌리기, 로그 저장, 재시작, 삭제를 메뉴에서 합니다.

<img src="docs/images/feature-manage.png" width="720" alt="USB 업데이트와 삭제 메뉴">

## 맞는 차

**G바디 iDrive 6(NBT EVO) 차량이면 모두 적용할 수 있습니다.** G30, G31, G32, G11, G12, G01, G02 등에서 iDrive 6이 들어간 차입니다.

| 필요한 것 | 설명 |
|---|---|
| iDrive 6 | iDrive 7 이상은 안 됩니다 |
| 순정 앞유리 HUD | 길 안내 그림이 나오는 곳입니다 |
| 카플레이 | 차에서 정상 동작해야 합니다 |
| 아이폰 | 안드로이드 오토에서는 길 안내가 나오지 않습니다 |

F바디와 MINI는 지원하지 않습니다.

> 개발과 실차 시험은 G30 530i 한 대로 했습니다. 다른 G바디는 방식이 같아 적용할 수 있지만 아직 실차로 확인하지 못했으니, 아래 설치 순서의 **점검**을 꼭 먼저 해 보세요. 써 보신 결과는 Issues에 차종과 함께 알려 주시면 도움이 됩니다.

## 처음 설치하기

처음 한 번만 케이블로 설치합니다. 그다음부터는 USB만으로 업데이트할 수 있습니다.

### 1. 준비물

- 주차한 차 (시동 ON, 설치가 끝날 때까지 끄지 않기)
- ENET 케이블 (차의 OBD 단자와 컴퓨터를 연결)
- 컴퓨터 또는 SSH 앱이 있는 휴대폰
- FAT32로 포맷한 USB 메모리 (Windows나 휴대폰으로 설치할 때)
- **헤드유닛의 SSH가 열려 있어야 합니다.** 대부분의 차는 처음에 닫혀 있습니다. 여는 방법은 여기서 다루지 않으니, 코딩 업체나 BMW 코딩 카페에서 먼저 준비하세요.

### 2. 설치 파일 받기

[Releases](https://github.com/bluerose2004/BMW-G-Body-ID6-Carplay-HUD/releases)에서 가장 최신 릴리즈의 zip을 받아 풉니다. `CPA_own_v4.5`처럼 버전이 붙은 폴더가 나옵니다. 아래의 폴더 이름은 받은 버전에 맞춰 읽으세요.

### 3. 설치

**Mac, Linux:** 케이블을 연결하고 푼 폴더에서 실행합니다.

```bash
cd CPA_own_v4.5
sh carplay-advanced.sh install --hud --dry-run    # 점검만 합니다. 아무것도 바꾸지 않습니다
sh carplay-advanced.sh install --hud              # 점검에 문제가 없으면 설치
sh carplay-advanced.sh restart                    # 헤드유닛 재시작
```

**Windows, 휴대폰:** `CPA_own_v4.5` 폴더를 USB 맨 위에 넣어 차에 꽂고, SSH로 접속해서 설치합니다. 명령은 [설치 안내의 방법 2](docs/install/INSTALL.md#방법-2-usb와-ssh로-휴대폰-ssh-앱-또는-windows)를 순서대로 따라 하세요.

점검에서 오류가 나오면 설치하지 말고, 나온 글을 Issues에 올려 주세요.

### 4. 확인

1. 헤드유닛이 다시 켜지면 아이폰 카플레이를 연결합니다.
2. 티맵에서 목적지를 넣고 안내를 시작합니다.
3. 앞유리 HUD에 길 안내 그림이 나오면 끝입니다.

설정은 iDrive의 **Media/Radio → CarPlay 고급 설정**에 있습니다. 미니맵은 처음에 꺼져 있으니 `설정 → 안내 모드 설정 → 경로 안내`에서 **미니맵 모드**를 고르세요.

<img src="docs/images/menu.png" width="480" alt="안내 모드 고르기">

지우고 싶을 때는 [삭제하기](#삭제하기)를 보세요.

## 업데이트

`CPA_own_v…` 폴더를 USB 맨 위에 넣고 메뉴에서 **USB로 업데이트 설치**를 누릅니다. USB에 있던 이전 폴더는 먼저 지웁니다.

다른 프로그램을 쓰고 있었다면 폴더 이름을 이렇게 둡니다.

| 지금 쓰는 것 | 폴더 이름 |
|---|---|
| CPA_own, [PirouetteFlip 버전](https://github.com/PirouetteFlip/bmw-evo-id6-carplay-advanced-6wb) (HUD 전용 설치) | `CPA_own_v4.5` 그대로 |
| [NEXTHUD](https://github.com/G30-ID6/NEXTHUD) (아이폰용) | `nbtevo-carplay-advanced`로 변경 |
| [NEXTHUD-AA](https://github.com/sunyruru/nexthud-aa) (안드로이드 오토용) | USB 업데이트로 적용되지 않음 |

다른 프로그램에서 넘어오는 업데이트는 PC에서 시험했고, 실제 차에서는 확인하지 못했습니다.

## 이전 버전으로 되돌리기

v4.4부터 됩니다. 업데이트한 뒤 문제가 있으면 USB 없이 메뉴에서 바로 전에 쓰던 버전으로 돌아갑니다.

1. 정차하고 시동을 켠 상태에서 `설정 → 공통 설정 → 이전 버전으로 되돌리기`로 들어갑니다.
2. 그 안의 항목을 누릅니다. 1~2분 뒤 헤드유닛이 스스로 다시 시작합니다. 그때까지 시동을 끄지 마세요.

- 설정은 그대로 남습니다. 실패하면 지금 버전을 그대로 씁니다.
- NEXTHUD에서 USB로 넘어왔다면 NEXTHUD와 그때의 설정으로 돌아갑니다.
- 처음 설치한 차처럼 돌아갈 버전이 없으면 아무것도 바뀌지 않습니다.
- PC에서 시험했고, 실제 차에서는 아직 확인하지 못했습니다.

## 삭제하기

### 메뉴에서 삭제 (권장)

노트북 없이 차에서 합니다. 주차하고 시동을 켠 상태에서 하세요.

1. iDrive에서 **Media/Radio → CarPlay 고급 설정**을 엽니다.
2. `설정 → 공통 설정 → 프로그램 삭제`로 들어갑니다.
3. 둘 중 하나를 고릅니다. 헤드유닛이 스스로 다시 시작할 때까지 시동을 끄지 마세요.

| 메뉴 | 결과 | 다시 쓰려면 |
|---|---|---|
| **기능만 끄고 다시 시작** | 순정 카플레이로 돌아갑니다. 메뉴와 설정은 남습니다 | USB로 업데이트 설치 |
| **완전히 삭제하고 다시 시작** | 프로그램, 설정, 지도, 로그, 백업까지 지웁니다. 메뉴도 없어집니다 | [처음 설치하기](#처음-설치하기)부터 다시 |

4. 다시 켜지면 카플레이를 연결해 순정 화면으로 나오는지 확인합니다.

잠깐 쉬고 싶거나 문제가 있는지 비교해 보려면 **기능만 끄기**가 편합니다.

### 케이블로 삭제 (메뉴가 안 열릴 때)

**Mac, Linux:** 케이블을 연결하고, 설치할 때 쓴 폴더에서 실행합니다.

```bash
cd CPA_own_v4.5
sh carplay-advanced.sh uninstall
sh carplay-advanced.sh restart
```

**Windows, 휴대폰:** SSH로 접속해 삭제합니다. 순서는 [설치 안내의 삭제](docs/install/INSTALL.md#삭제-순정-상태로)에 있습니다. 케이블로 삭제하면 백업 폴더가 남는데, 아무것도 실행하지 않으니 그대로 두어도 되고 같은 안내에 지우는 방법도 있습니다.

순정 시스템 파일은 덮어쓰지 않으므로, 삭제하고 다시 시작하면 설치 전 상태로 돌아갑니다.

## 주의

- 차의 헤드유닛에 설치하는 비공식 프로그램입니다. **아무 보증이 없으며, 설치와 사용의 책임은 사용자에게 있습니다.**
- 설치와 설정은 주차한 상태에서 하세요. 실제 도로 표지와 신호가 언제나 먼저입니다.
- 디버그 로그에는 순정 내비가 남긴 위치 기록이 들어갈 수 있습니다. 로그를 공개된 곳(Issues 등)에 그대로 올리지 마세요.
- 전국 도로 자료는 지역에 따라 빠진 길이 있을 수 있습니다.

## 폴더

| 폴더 | 내용 |
|---|---|
| `src/` | 소스. HUD 그림은 `pipdraw.h`, 미니맵은 `minimap.h`와 `streets.h` |
| `plugin/` | 차에 들어가는 빌드 결과물과 전국 도로 자료(`roadkind.bin`) |
| `tools/` | 도로 자료, 그림, 메뉴를 만드는 도구 |
| `tests/` | 자동 시험. `python3 -m pytest tests` (root가 아닌 계정, clang과 ksh 필요) |
| `docs/upstream/` | 바탕이 된 프로젝트의 원래 문서 |

빌드는 `bash build.sh`이고 clang과 ld.lld가 필요합니다. BMW의 펌웨어나 소프트웨어는 들어 있지 않습니다.

## 출처와 라이선스

이 프로젝트는 아래 작업을 바탕으로 만들었습니다. 파일별 출처는 [NOTICE](NOTICE)에 있습니다.

- **nbtevo-carplay-advanced** (st1ng 외 기여자): 처음 바탕
- **[bmw-evo-id6-carplay-advanced-6wb](https://github.com/PirouetteFlip/bmw-evo-id6-carplay-advanced-6wb)** (PirouetteFlip): 이 프로젝트가 고쳐 쓴 버전. G30 부분은 대구ll오사방 님의 작업
- **[NEXTHUD](https://github.com/G30-ID6/NEXTHUD)** (CopyLeftS) / NBT-AAD (nanaisu): HUD에 그림을 띄우는 부분, HUD 자동 복구의 신호
- **[nexthud-aa](https://github.com/sunyruru/nexthud-aa)** (sunyruru): 문서와 아이디어 참고
- HUD의 AR, 일반, 미니맵 화면과 G30용 변경: 상허니

프로그램은 **[PolyForm Noncommercial 1.0.0](LICENSE)**입니다. 개인의 비상업적 사용만 되며, **판매와 유료 설치는 안 됩니다.** 재배포할 때는 LICENSE와 NOTICE를 함께 두어야 합니다.

`plugin/roadkind.bin`의 도로망은 © OpenStreetMap contributors의 자료로 만들었고 [ODbL 1.0](https://www.openstreetmap.org/copyright)을 따릅니다. 차에서는 시동 후 HUD에 출처가 5초 나오고, 라이선스는 `설정 → 공통 설정 → 지도 자료 정보`에 있습니다. 도로 종류는 국가교통정보센터의 전국표준노드링크로 만들었습니다.

BMW, Apple, 티맵과 관계없는 개인 프로젝트이며 공식 제품이 아닙니다. 상표는 각 소유자의 것입니다.
