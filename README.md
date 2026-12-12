# Finance Terminal

개인적으로 주가와 코인 시세를 빠르고 한눈에 보기 위해 만든 **C++20 / Qt6 네이티브 데스크톱 금융 터미널**입니다.
매수·매도 주문 기능은 의도적으로 넣지 않은 **순수 조회 · 차트 · 분석 전용** 프로그램입니다.

---

## 사진

<img width="3837" height="2100" alt="Screenshot 2026-12-13 071010" src="https://github.com/user-attachments/assets/052dabac-8cb3-42e0-9d40-5fadb722e0a4" />

---

## 주요 기능

* **실시간 주가 & 코인 스트리밍 (무료 / API 키 불필요)**
  * **미국·한국 주식**: Yahoo Finance HTTP + 실시간 WebSocket (`wss://streamer.finance.yahoo.com`)
  * **암호화폐**: Binance 공개 REST + 실시간 WebSocket (`wss://stream.binance.com:9443`)
  * **속보 뉴스 (`TOP`)**: FinancialJuice 실시간 속보 피드 (30초 자동 갱신)
  * **미국 기업 공시 (`CF`)**: SEC EDGAR (`10-K`, `10-Q`, `8-K`)
  * **거시경제 (`ECO`)**: FRED API (`FRED_API_KEY` 환경변수 설정 시) / Yahoo 국채금리·VIX·환율 자동 폴백
* **네이티브 `QPainter` 캔들 차트 (`GP`)**
  * **세션 구분 (`1D` / `5D` 5분봉)**: 프리장 · 본장 · 애프터 · 오버나잇 배경색 구분 + 본장 최종가 & 현재 세션 시간대 주가 동시 표시
  * **기술 지표 토글**: 이동평균선(`MA 20 / 50 / 60 / 100 / 120 / 200 / 300`), 볼린저밴드(`BB`), `RSI(14)`, `MACD(12,26,9)`, 시각적 시그널 마커(`▲ GC/OS`, `▼ DC/OB`)
  * **`SCORE MIX` 게이지 리본**: 추세·RSI·MACD·볼린저·모멘텀 5개 지표를 `-100 ~ +100` 게이지로 한눈에 요약
* **멀티 시세 전광판 (`MON` / `F9`)**
  * 여러 종목을 카드형 그리드로 띄워 **30일 미니 차트(스파크라인) + 실시간 가격 변동 플래시** 모니터링 (창 밖으로 분리해 서브 모니터 전광판처럼 사용 가능)
* **기업명 실시간 검색 자동완성**
  * 티커를 외우지 않아도 `nvidia`, `palantir`, `삼성전자`, `비트코인` 등 기업명 입력 시 드롭다운 목록 표시
* **10년 전략 백테스트 (`BT`)**
  * 순수 C++20 백테스트 엔진: 수수료+슬리피지 0.1%, 다음 봉 시가 체결, **70% In-Sample / 30% Out-of-Sample** 분할 검증 vs Buy & Hold 비교
* **멀티 윈도우 + 도킹 워크스페이스**
  * 최대 4개 독립 터미널 창(`Ctrl+N` / `F8`) + 내부 `QDockWidget` 자유 분할·탭·분리 및 레이아웃 자동 저장

---

## 아키텍처 (5-레이어 저결합 구조)

의존성 꼬임을 막고 추후 **Windows ARM64 / x86_64 / Android** 확장이 쉽도록 CMake 정적 라이브러리로 단방향 의존성을 강제했습니다.

```text
Layer 4: app         (main.cpp + AppController — 유일한 조립 계층)
   ├──▶ Layer 3: ft_ui       (Qt6::Widgets — HTTP/엔진 모름, 렌더링 전용)
   ├──▶ Layer 2: ft_data     (Qt6::Network / WebSockets — 프로바이더별 독립 분리)
   └──▶ Layer 1: ft_backtest (순수 C++20, Qt 의존성 0%)
              │
              ▼
         Layer 0: ft_domain  (순수 C++20, Qt 의존성 0% — 모델·파서·지표·로거)
```

---

## 커맨드 & 단축키

| 입력 예시 | 기능 |
| :--- | :--- |
| `NVDA GP` / `NVDA GP 1D` / `삼성전자` | 캔들 차트 (`1D`, `5D`, `1M`, `3M`, `6M`, `1Y`, `5Y`, `10Y`) |
| `BTC GP` / `ETH GP` | 암호화폐 실시간 WebSocket 차트 |
| `NVDA DES` | 종목 개요 & 52주 고/저 |
| `NVDA BT` / `삼성전자 BT` | 10년 백테스트 (70/30 OOS) |
| `MON` (`F9`) | 멀티 종목 미니차트 시세판 |
| `WEI` (`F2`) | 글로벌 지수·환율·크립토 전광판 |
| `ECO` (`F6`) | 거시경제 지표 |
| `TOP` (`F7`) / `NVDA N` | FinancialJuice 속보 / 종목 뉴스 |
| `NVDA CF` | SEC EDGAR 공시 |
| `F8` / `Ctrl+N` | 새 터미널 창 띄우기 (최대 4개) |
| `F12` | 실시간 디버그 트레이스 로그 (`[CMD]`, `[NET]`, `[BT]`, `[UI]`) |

---

## 빌드 방법 (Windows ARM64 / CMake)

### 요구 사항
* C++20 컴파일러 (Visual Studio MSVC / Clang / GCC)
* CMake 3.22+, Ninja
* Qt 6.8+ (`Core`, `Network`, `WebSockets`, `Widgets`)

### Windows ARM64 원클릭 빌드
```bat
build_arm64.bat
```

### 일반 CMake 빌드 (x86_64 / ARM64 / Linux / macOS)
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="/path/to/Qt/6.8.3/<kit>"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

---

## Inspiration & Credits

* 블룸버그 터미널의 커맨드 기반 멀티 패널 워크플로우와, X(트위터)에 공유된 오픈소스 금융 터미널·퀀트 대시보드 아이디어에서 영감을 받아 **C++20 / Qt6 네이티브로 처음부터 새롭게 구현**했습니다.

---

## Disclaimer

* 본 프로젝트는 개인적인 주가 조회 및 학습 목적으로 제작되었습니다.
* 매매/주문 실행 기능은 포함되어 있지 않으며, 표시되는 모든 데이터와 지표·백테스트 결과는 투자 조언이 아닙니다.
* 시세 및 뉴스 데이터는 Yahoo Finance, Binance, FinancialJuice, SEC EDGAR, FRED의 공개 엔드포인트를 통해 실시간으로 불러옵니다.
