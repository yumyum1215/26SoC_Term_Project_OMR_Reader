# Zynq 기반 6과목 OMR 자동 채점기

HUINS RPS-Z7020-TK · Vivado 2019.1 · Xilinx SDK 2019.1 · v3.4.4

- 팀 김승우, 최현서
- 정규 6과목 100점 만점. 수학 앞면 15문항·뒷면 5문항, 나머지 과목 앞면 20문항.
- OV5640 실시간 미리보기와 정렬 검사, 캡처, 객관식 판독, FPGA CNN 숫자 인식, 서보 양면 전환, SD 기록·과목별 집계.

## 최종 프로젝트와 자료

| 내용 | 위치 |
|---|---|
| Vivado 통합 프로젝트 | [omr_with_accel.xpr](OMR_Term_project/build/vivado/omr_with_accel.xpr) |
| 실행용 PL 비트스트림 및 PS ELF, HDF | [hardware](OMR_Term_project/hardware) |
| PS·PL 소스, IP, 빌드 및 모델 관련 코드 | [source](OMR_Term_project/source) |
| SD 카드용 정답·설정·CNN 가중치 | [sd](OMR_Term_project/sd) |
| 보드 조작, SD 준비, 재빌드 안내 | [프로젝트 안내](OMR_Term_project/README.md) |
| 시스템 설계 및 기능 분담 | [시스템 아키텍처](docs/system-architecture.md) |
| 발표 자료 및 답안지 | [docs](docs) |
| 개발 일정 | [schedule](docs/schedule.md) |

[시연용 정답표 PDF](docs/answer-sheets/시연용-정답표.pdf) · [과목별 인쇄용 답안지](docs/answer-sheets/forms)

A4 실제 크기(100%)로 인쇄하고 재단선에 따라 오린다. 수학은 앞뒤 방향을 맞춰 양면 인쇄한다. 보드에서 1번은 앞면 촬영, 2번은 뒷면 촬영, 3번은 과목별 집계, 4번은 기록 초기화 또는 양면 채점 취소이다.

## 평가 기준 및 개발 일정

보드 활용도(난이도), 완성도, 창의성, 발표를 동일 가중치로 평가한다. 발표는 10~15분이며 프로젝트 미구현 시 큰 폭으로 감점된다.

![개발 간트차트](docs/omr-gantt.png)

기간 2026년 11월 9일–12월 7일. 세부 담당 및 개발 일정은 [개발 일정](docs/schedule.md)에 정리했다.

