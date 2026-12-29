"""WPKT keeps packet headers and network names, never packet contents."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest


class WifiPackets(unittest.TestCase):
    @unittest.skipUnless(shutil.which('cc'), 'Host C compiler unavailable')
    def test_only_headers_are_kept(self):
        source = (Path(__file__).resolve().parents[1] / 'main/families/c5_c6_c61/wifi_packets.h').read_text()
        function = re.search(r'static unsigned wp_header\(.*?\n}\n', source, re.S).group(0)
        code = r'''#include <assert.h>
#include <stdint.h>
typedef enum { WIFI_PKT_MGMT, WIFI_PKT_CTRL, WIFI_PKT_DATA, WIFI_PKT_MISC } wifi_promiscuous_pkt_type_t;
''' + function + r'''
int main(void) {
 uint8_t p[1600] = {0};
 p[0]=0x08; p[1]=0x01; assert(wp_header(p,1500,WIFI_PKT_DATA)==24);          /* plain data */
 p[0]=0x88;            assert(wp_header(p,1500,WIFI_PKT_DATA)==26);          /* + QoS */
 p[1]=0x03;            assert(wp_header(p,1500,WIFI_PKT_DATA)==32);          /* + fourth address */
 p[0]=0x08;            assert(wp_header(p,1500,WIFI_PKT_DATA)==30);
 assert(wp_header(p,1,WIFI_PKT_DATA)==0 && wp_header(p,10,WIFI_PKT_DATA)==10);
 assert(wp_header(p,10,WIFI_PKT_CTRL)==10 && wp_header(p,100,WIFI_PKT_CTRL)==16);
 p[0]=0x80; p[36]=0; p[37]=5; assert(wp_header(p,300,WIFI_PKT_MGMT)==43);    /* beacon and its name */
 assert(wp_header(p,40,WIFI_PKT_MGMT)==40);                                  /* cut short */
 p[37]=33; assert(wp_header(p,300,WIFI_PKT_MGMT)==24);                       /* invalid name length */
 p[0]=0xd0; p[37]=5; assert(wp_header(p,300,WIFI_PKT_MGMT)==24);             /* other management: header only */
 assert(wp_header(p,300,WIFI_PKT_MISC)==0);
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as temp:
            c = Path(temp) / 'wpkt.c'; c.write_text(code)
            subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-fsanitize=address,undefined', str(c), '-o', str(Path(temp) / 'wpkt')], check=True)
            subprocess.run([str(Path(temp) / 'wpkt')], check=True)


if __name__ == '__main__':
    unittest.main()
