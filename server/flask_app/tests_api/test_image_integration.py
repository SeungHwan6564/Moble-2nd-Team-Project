"""Three-camera binary transport in isolated HTTP stubs, never operational DB."""
import struct
from test_gateway import app, client, server, view


def bmp(color):
    pixels=(bytes(color)*2+b'\0\0')*2
    return (b'BM'+struct.pack('<IHHI',54+len(pixels),0,0,54)
            +struct.pack('<IiiHHIIiiII',40,2,2,1,24,0,len(pixels),0,0,0,0)+pixels)


def test_three_camera_ids_bytes_judgments_and_pin_details_stay_together(client, server):
    display=view()
    expected={}
    for i,camera in enumerate(display['cameras'],1):
        camera['image_url']=f'/api/v1/mfc/images/{i}'
        expected[i]=bmp((20*i,40*i,60*i))
        server.put(f'/api/v1/mfc/images/{i}',expected[i],mime='image/bmp')
    server.put('/api/v1/mfc/inspections/1',display)
    response=client.get('/api/dashboard/passages/1')
    assert response.status_code==200
    for i,camera in enumerate(response.json['data']['display']['cameras'],1):
        assert camera['image_proxy_url']==f'/api/images/{i}'
        image=client.get(camera['image_proxy_url'])
        assert image.status_code==200 and image.data==expected[i]
        assert image.headers['Cache-Control']=='no-store'
    assert response.json['data']['display']['cameras'][1]['missing_pin_numbers']==[3,6]
    assert server.requests==[('GET','/api/v1/mfc/inspections/1'),('GET','/api/v1/passages/1')]+[
        ('GET',f'/api/v1/mfc/images/{i}') for i in (1,2,3)]


def test_deleted_file_is_not_a_broken_success_or_other_camera_image(client, server):
    display=view();display['cameras'][1]['image_url']='/api/v1/mfc/images/2'
    server.put('/api/v1/mfc/inspections/1',display)
    server.put('/api/v1/mfc/images/2',{'code':'IMAGE_NOT_AVAILABLE','message':'secret path'},status=404)
    data=client.get('/api/dashboard/passages/1').json['data']
    result=client.get(data['display']['cameras'][1]['image_proxy_url'])
    assert result.status_code==404 and result.json['error']['code']=='IMAGE_NOT_AVAILABLE'
    assert 'secret path' not in result.text


def test_new_image_asset_is_loaded_before_dashboard_code(client, server):
    html=client.get('/inspections/1').text
    assert html.index('inspection_images.js')<html.index('api_dashboard.js')
    assert client.get('/static/inspection_images.js').status_code==200
    assert not server.requests
