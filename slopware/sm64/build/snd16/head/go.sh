cd ~/sm64sa1/head; rm -f pics/*.ppm; timeout 60 ./run ${1:-60} pics ${2:-2} 2>&1 | tail -15; ls pics | wc -l
