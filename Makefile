clean:
	rm -rf ./build
.PHONY : clean

build:
	./build.sh
.PHONY : build

deploy:
	sudo ./deploy.sh
.PHONY : deploy