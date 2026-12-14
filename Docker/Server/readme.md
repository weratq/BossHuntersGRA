## Подготовка машины хоста

Докер внутри контейнера работает не из под рута, поэтому чтобы он имел права на запись файлов на хосте ему надо создать специальную папку и дать к ней доступ.
Для этого на хосте надо добавить юзера с id 7777

	sudo groupadd -r -g 777 unreal && sudo useradd -r -g unreal -u 777 unreal

Потом создать папку

	sudo mkdir /var/BossHuntersGRA && sudo chown unreal -R /var/BossHuntersGRA

Эта папка в дальнейшем используется при запуске контейнера.
В теории несколько серваков могут использовать одну папку, но лучше под каждый создавать свою

## Запуск контейнера с сервером

Команда для запуска контейнера:

	docker run -d \
	-p 7777:7777/tcp \
	-p 7777:7777/udp \
	-v /var/BossHuntersGRA:/var/lib/server/BossHuntersGRA/Saved \
	--name BossHuntersGRAserver \
	weratq/BossHuntersGRA

Список доступных версий можно посмотреть тут: http://ec2-18-159-254-248.eu-central-1.compute.amazonaws.com:5000/v2/bosshuntersgra/server/tags/list
Версии попадают сюда после сборки.

## Основное по докеру
Список запущенных контейнеров
	
	docker ps

Список всех контейнеров
	
	docker ps -a

Остановить контейнер

	docker stop {id|name}

Уничтожить контейнер

	docker rm -f {id|name}

Список локальных образов
	
	docker images

Почистить все локальный образы которые не связаны с существующими контейнерами

	docker image prune -a