"""Smoke test of the bundled AirClimate serial firmware."""
import argparse
import time

def check(port):
    def expect(command, key, value):
        port.write((command+'\r\n').encode())
        end=time.monotonic()+6
        expected=('"key":"'+key+'","value":"'+value+'"').encode()
        while time.monotonic()<end:
            if expected in port.readline():
                print('PASS',command,'->',key,value)
                return
        raise RuntimeError('No expected response for '+command)
    expect('temperature 25','temperature','25')
    expect('temperature 30','fan','high')
    expect('temperature 21','fan','low')
    expect('fan auto','fan','auto')
    expect('temperature 25','temperature','25')
    expect('status','fan','auto')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('port')
    args=parser.parse_args()
    import serial
    with serial.Serial(args.port,115200,timeout=.25,write_timeout=3) as port:
        time.sleep(3)
        port.reset_input_buffer()
        check(port)
