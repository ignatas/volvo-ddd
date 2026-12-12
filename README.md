# Volvo DDD — XC70 MY2005 (D5244T)

Готовый DIY-набор: **штатная HU-650 + Bluetooth** и **CAN-телеметрия на iPhone по Wi‑Fi**.

## Начни здесь

### 👉 [`docs/START_HERE.md`](docs/START_HERE.md) — общий план  
### 👉 [`docs/WIRING.md`](docs/WIRING.md) — пайка и подключение с картинками

## Коротко

| Задача | Решение |
|--------|---------|
| Музыка + треки с руля | BlueMusic в разъём CD-changer HU-650 → [`music/`](music/) |
| Параметры машины | LILYGO T-2CAN → SoftAP `Volvo-DDD` → http://192.168.4.1/ → [`firmware/`](firmware/) |
| Опрос | 1 секунда, **только** после кнопки «Включить» |

## Структура

```
docs/START_HERE.md   ← главная инструкция
docs/BOM.md          список покупок
music/               Bluetooth к HU-650
firmware/            прошивка ESP32
legacy/              старый Arduino Due + Kenwood (архив)
```

## Целевая машина

Volvo XC70 · MY2005 · D5244T · AW55-51SN · AWD · HU-650
