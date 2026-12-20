"""Read or set one LAN relay using CoAP UDP."""
import argparse, asyncio, ipaddress
import aiocoap
p=argparse.ArgumentParser()
p.add_argument('ip',type=ipaddress.IPv4Address)
p.add_argument('action')
p.add_argument('--key',default='temperature')
a=p.parse_args()
async def main():
    c=await aiocoap.Context.create_client_context(transports=['udp6'])
    try:
        url=f'coap://{a.ip}:5683/airngin/{a.key}'
        async def send(code,data=b''):
            req=aiocoap.Message(code=code,uri=url,payload=data)
            res=await asyncio.wait_for(c.request(req).response,8)
            print(res.code,res.payload.decode())
            if not res.code.is_successful():raise SystemExit(1)
            return res.payload
        if a.action!='get':await send(aiocoap.PUT,a.action.encode())
        state=await send(aiocoap.GET)
        if (a.action!='get' and state!=a.action.encode()):
            raise SystemExit('Unexpected state')
    finally:await c.shutdown()
asyncio.run(main())
