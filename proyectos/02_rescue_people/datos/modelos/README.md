# Modelos

| Fichero | Origen | sha256 | Licencia |
|---|---|---|---|
| `face_detection_yunet_2022mar.onnx` | [OpenCV Zoo](https://github.com/opencv/opencv_zoo/tree/main/models/face_detection_yunet), commit `c97242c` (ya no está en la rama principal) | `50ef07f702a31741ca46a4c0d947773b64143b9362780237bf0d427d6c79bab7` | MIT |

Es la última versión de YuNet compatible con `cv::FaceDetectorYN` de OpenCV 4.5. La de `2023mar` carga, pero falla al ejecutarse porque necesita OpenCV ≥ 4.8. La entrada tiene que tener ancho y alto múltiplos de 32: `caras.cpp` rellena la ROI. La misión la usa con `-p cascada:=yunet`.
