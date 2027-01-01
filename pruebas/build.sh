A=ext/a_droneid; Z="v/bin/python -m ziglang cc -O2 -shared -fPIC -fno-sanitize=all -w"
$Z -DDDEC_INTFFT=1 -DDDEC_SEARCH=96 -DDDEC_COPY_SAMPLES=13000 -DDDEC_TRUNC=2200 -DDDEC_ATTEMPTS=1 -I$A/components/droneid -I$A/firmware/esp32c5/main $A/components/droneid/droneid_dec.c $A/components/droneid/cp_detect.c $A/firmware/esp32c5/main/c5_fast.c $A/firmware/esp32c5/main/sens.c $A/firmware/esp32c5/main/sens_fast.c -lm -o libc5.so


v/bin/python -m ziglang cc -O2 -shared -fPIC -fsanitize=undefined -fsanitize-trap=undefined -Wall -Wextra -Is3/main t_core.c s3/main/radar_core.c s3/main/radar_draw.c -lm -o libcore.so
