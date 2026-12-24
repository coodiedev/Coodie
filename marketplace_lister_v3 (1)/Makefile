build/app.exe: src/main.cpp include/*.hpp
	@if not exist build mkdir build
	g++ -std=c++17 -O2 -Iinclude src/main.cpp -o build/app.exe -static -mwindows -lwinhttp -lcomdlg32 -lgdiplus -lgdi32 -lshell32
