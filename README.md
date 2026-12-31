# BMW G바디 ID6 카플레이 HUD (CPA_own v4.3)

아이폰 카플레이의 길 안내(티맵 등)를 BMW 순정 앞유리 HUD에 그림으로 보여 주는 개인 프로젝트입니다.

![미니맵 모드, 단속 카메라가 다가올 때](docs/images/minimap-highway.png)

*도로 배경은 가상 그림입니다. 이 문서의 HUD 화면은 프로그램이 그린 예시이고, 지도와 지명은 지어낸 것입니다.*

**[시뮬레이터에서 미리 보기](https://claude.ai/artifact/N3orWunukXBsxB4qgvRgpy)** · [설치 안내](docs/install/INSTALL.md) · [변경 내용](CHANGELOG.md) · [출처와 라이선스](NOTICE)

## 화면

| 미니맵 모드 | AR 모드 |
|---|---|
| ![시내 회전](docs/images/minimap-turn.png) | ![AR 모드](docs/images/ar-mode.png) |
| 고속도로 출구 | 목적지 도착 |
| ![고속도로 출구](docs/images/minimap-exit.png) | ![목적지 도착](docs/images/minimap-arrival.png) |

- **일반, AR, 미니맵 모드**를 경로 안내와 안심주행에 따로 고를 수 있습니다.
- 평소에는 일반이나 AR 화면을 쓰고, **회전 150m 전이나 도착 300m 전부터만** 미니맵이 나오게 할 수도 있습니다.
- 차선, 단속 카메라, 도로명, 노래 제목, 남은 시간과 거리를 보여 줍니다.
- 메뉴에서 USB 업데이트, 로그 저장, 재시작, 삭제를 할 수 있습니다.

## 맞는 차

| 차 | 상태 |
|---|---|
| G30 530i, iDrive 6(NBT EVO), 이더넷 계기판, 순정 HUD | 이 차 한 대에 맞춰 만들고 시험했습니다 |
| 같은 방식의 다른 G바디 | 확인하지 못했습니다 |
| F바디, MINI, iDrive 7 이상 | 지원하지 않습니다 |

**아이폰 카플레이 전용**입니다. 안드로이드 오토에서는 길 안내가 나오지 않습니다.

## 설치와 업데이트

처음 설치하려면 헤드유닛의 SSH가 열려 있어야 합니다. 순서는 [설치 안내](docs/install/INSTALL.md)에 있습니다.

이미 다른 버전을 쓰고 있다면 USB로 바꿀 수 있습니다. `CPA_own_v4.3` 폴더를 USB 맨 위에 넣고 메뉴에서 USB 업데이트를 누릅니다.

| 지금 쓰는 것 | 폴더 이름 |
|---|---|
| CPA_own, [PirouetteFlip 버전](https://github.com/PirouetteFlip/bmw-evo-id6-carplay-advanced-6wb) (HUD 전용 설치) | `CPA_own_v4.3` 그대로 |
| [NEXTHUD](https://github.com/G30-ID6/NEXTHUD) (아이폰용) | `nbtevo-carplay-advanced`로 변경 |
| [NEXTHUD-AA](https://github.com/sunyruru/nexthud-aa) (안드로이드 오토용) | USB 업데이트로 적용되지 않음 |

다른 버전에서 넘어오는 업데이트는 PC에서 시험했고, 실제 차에서는 확인하지 못했습니다.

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
- **[NEXTHUD](https://github.com/G30-ID6/NEXTHUD)** / NBT-AAD (nanaisu): HUD에 그림을 띄우는 부분
- **[nexthud-aa](https://github.com/sunyruru/nexthud-aa)** (sunyruru): 문서와 아이디어 참고
- HUD의 AR, 일반, 미니맵 화면과 G30용 변경: 상허니

프로그램은 **[PolyForm Noncommercial 1.0.0](LICENSE)**입니다. 개인의 비상업적 사용만 되며, **판매와 유료 설치는 안 됩니다.** 재배포할 때는 LICENSE와 NOTICE를 함께 두어야 합니다.

`plugin/roadkind.bin`의 도로망은 © OpenStreetMap contributors의 자료로 만들었고 [ODbL 1.0](https://www.openstreetmap.org/copyright)을 따릅니다. 도로 종류는 국가교통정보센터의 전국표준노드링크로 만들었습니다.

BMW, Apple, 티맵과 관계없는 개인 프로젝트이며 공식 제품이 아닙니다. 상표는 각 소유자의 것입니다.
