.PHONY: web serve-web build flash monitor clean

web:
	python3 pre_extra_script.py

serve-web:
	python3 components/web_server/www/dev_server.py

build: web
	pio run

flash: web
	pio run -t upload

monitor:
	pio device monitor

clean:
	pio run -t clean
