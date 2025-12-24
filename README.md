### Требования
- Компилятор C++ с поддержкой C++17 (g++, clang++, MSVC)
- OpenGL и GLUT (для визуализации, опционально)

### Компиляция

#### Windows (MinGW, PowerShell или CMD)
```powershell
g++ -std=c++17 -O2 -Wall -I"C:\mingw64\freeglut\include" -L"C:\mingw64\freeglut\lib\x64" lab4_main.cpp -o lab4_main.exe -DUSE_OPENGL -lfreeglut -lglu32 -lopengl32
```

#### Linux/Mac
```bash
g++ -std=c++17 -O2 -Wall lab4_main.cpp -o lab4_main -DUSE_OPENGL -lglut -lGLU -lGL
```

#### Без OpenGL (только экспорт моделей)
```powershell
# Windows
g++ -std=c++17 -O2 -Wall lab4_main.cpp -o lab4_main.exe

# Linux/Mac
g++ -std=c++17 -O2 -Wall lab4_main.cpp -o lab4_main
```

### Использование

```powershell
.\lab4_main.exe config.json
```

Для разных моделей отражения:
```powershell
.\lab4_main.exe config_lambert.json
.\lab4_main.exe config_phong.json
.\lab4_main.exe config_torrance.json
```

### Конфигурация (config.json)

Файл `config.json` содержит настройки программы:

- **depthMap.filename** - путь к файлу карты глубины
- **light.direction** - направление света [x, y, z]
- **light.intensity** - интенсивность света
- **viewer.position** - позиция наблюдателя
- **reflectionModel.type** - тип модели отражения: "lambert", "phong", "torrance-sparrow"
- **export.format** - формат экспорта: "stl", "obj", "ply"
- **export.filename** - имя выходного файла
- **image.output** - имя файла изображения BMP
- **image.width/height** - размеры изображения

### Модели отражения

1. **Ламберта** - простая диффузная модель
2. **Фонга** - модель с зеркальным отражением
3. **Торенса-Сперроу** - физически корректная модель для шероховатых поверхностей

### Форматы экспорта

- **STL** - стандартный формат для 3D печати
- **OBJ** - универсальный формат для 3D моделей
- **PLY** - формат для хранения полигональных моделей

### Управление в OpenGL

- **S** - сохранить изображение в BMP
- **Q** или **ESC** - выход

### Структура проекта

- `lab4_main.cpp` - основной файл программы
- `config.json` - файл конфигурации
- `DepthMap_13.dat` - карта глубины (вариант 13)

