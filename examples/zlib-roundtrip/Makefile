AMLC=amlc.jar
CMD=java -jar $(AMLC)

build:
	$(CMD) build . -bt macos-arm

build-linux-x64:
	$(CMD) build . -bt linux-x64

build-amigaos:
	$(CMD) build . -bt amigaos_docker

run:
	$(CMD) run . -bt macos-arm
