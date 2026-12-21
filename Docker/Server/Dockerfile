# syntax=docker/dockerfile:1
FROM nvidia/opengl:1.0-glvnd-runtime-ubuntu20.04


RUN groupadd -r -g 7777 unreal && useradd -m -r -g unreal -u 7777 unreal

EXPOSE 7777/tcp
EXPOSE 7777/udp


COPY --chown=unreal . /var/lib/server


WORKDIR /var/lib/server

USER unreal

ENTRYPOINT ["./BossHuntersServer.sh"]
CMD ["-log", "-port=7777"]
