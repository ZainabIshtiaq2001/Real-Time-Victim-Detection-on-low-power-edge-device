# Real-Time Victim Detection on a Low-Power Edge Device

Person detection for flood search and rescue, running on an STM32N6 (NPU) with an ESP32-CAM camera.

**Pipeline:** ESP32-CAM -> (SPI) -> STM32N6 YOLO INT8 detection -> boxes to an Arduino Mega TFT display, and person frames to a PC over WiFi.

## System
<img src="Demo-1/Images/system_pipeline_and_wiring.png" width="380" alt="System pipeline and SPI wiring">
<img src="Demo-1/Images/bench_setup_landscape.jpg" width="260" alt="Bench setup: ESP32-CAM, STM32N6 Nucleo and Arduino Mega with TFT">

## Folders
| Folder | Content |
|---|---|
| `1- Dataset preparation` | Frame extraction, annotation, cleaning and train/val/test split scripts |
| `Demo-1/ESP32CAM` | ESP32-CAM sketch (camera to N6 over SPI) |
| `Demo-1/N6 codes` | STM32N6 application code |
| `Demo-1/TFT code` | Arduino Mega TFT display sketches |
| `Demo-1/Ground_Station` | PC receiver for the ESP32-CAM WiFi feed (`pc_receiver.py`) |

## Dataset
Rural flood dataset (YOLO annotated) on Kaggle: https://www.kaggle.com/datasets/zainabishtiaqali/rural-flood-dataset-pkt-yolo-annotated-ds46/data
