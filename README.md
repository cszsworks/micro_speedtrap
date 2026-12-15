



# Micro Speedtrap

ESP32-alapú sebességmérő két távolságérzékelővel. Ha egy tárgy egymás után elhalad a két érzékelő előtt, a program a köztük eltelt időből kiszámolja a sebességét és a haladás irányát. Az eredményeket egy megnyitható weboldalon mutatja.

## Miből készült

- ESP32 fejlesztőpanel
- 1 breadboard + csatlakozások
- 2 db VL53L0X távolságérzékelő
- 3d tervezett, nyomtatott fix modul ház, LEGO kockákon
- PlatformIO C++ Arduino library
  <img width="1125" height="865" alt="image" src="https://github.com/user-attachments/assets/a24e57d9-3978-4e1a-bf31-a9903ecbecce" />


## Bekötés

Az alapértelmezett ESP32 lábkiosztás:

|Funkció - ESP32 láb 
|I2C SDA - GPIO 21 
|I2C SCL - GPIO 22 
|1. érzékelő XSHUT - GPIO 19 
|2. érzékelő XSHUT - GPIO 18 

<img width="1215" height="911" alt="image" src="https://github.com/user-attachments/assets/82864953-57cf-4e6d-bb66-864b4931b6f0" />


## Fordítás és feltöltés

Nyisd meg a projektet PlatformIO-ban, válaszd ki az `esp32dev` környezetet, majd fordítsd és töltsd fel a programot. (Build majd Upload)

## Használat

Bekapcsolás után az ESP32 `MicroSpeedtrap` néven Wi-Fi hálózatot indít. Csatlakozz hozzá a `speedtrap123` jelszóval, majd nyisd meg a soros monitorban kiírt IP-címet. Alapértelmezés szerint ez `192.168.4.1`.

A weben látható az utolsó mért sebesség, az irány, a mérési idő, az érzékelők állapota és az áthaladások száma. A beállításoknál megadható a két érzékelő távolsága és az érzékelési küszöb.

https://github.com/user-attachments/assets/d094e028-096a-4687-87fe-e613d9e4f52b

## FÁjlrendszer

- `src/main.cpp` – érzékelők indítása és kalibrálása, tárgyészlelés, irányszámítás és sebességmérés.
- `src/SpeedTrapWeb.cpp` – a weboldal, a Wi-Fi hozzáférési pont és az HTTP API kezelése.
- `src/SpeedTrapWeb.h` – a webes felület és a mérési program közös adatai.
- `platformio.ini` – ESP32/Arduino buildbeállítások és függőségek.
