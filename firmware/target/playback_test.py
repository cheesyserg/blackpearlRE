"""Playback regressions on the sealed firmware, independent of the factory image."""
import re
import struct
import unittest
from unicorn import UC_HOOK_MEM_READ, UC_HOOK_CODE
from unicorn.riscv_const import (UC_RISCV_REG_A0, UC_RISCV_REG_RA,
                                UC_RISCV_REG_SP, UC_RISCV_REG_PC, UC_RISCV_REG_ZERO)
from emulate import target, player, gp, fmt, stream, buf, put, get

IMAGE = (target / 'black-pearl-hybrid.bin').read_bytes()
SYMBOL = {name: int(addr, 16) for addr, name in re.findall(
    r'^ +0x([\da-f]+) +(\w+)(?: = \.)?$', (target / 'firmware.map').read_text(), re.M)}
USB = 0x200d0000
EP7 = gp + 0x1b2d4
FIFO = USB + 60
WORDS = 4800
END = buf + 4 * WORDS


class Playback(unittest.TestCase):
    def setUp(self):
        m = self.m = player(IMAGE, False)
        m.mem_write(SYMBOL['bss_start'], bytes(SYMBOL['bss_end'] - SYMBOL['bss_start']))
        self.call('init_play', stream)
        put(m, fmt, 48000)
        put(m, gp - 0x78c, 1)
        put(m, EP7 + 4, 3072)
        put(m, EP7 + 12, 7)
        put(m, stream + 40, 2)  # already playing, no DoP probe
        put(m, stream+52, 0)  # DMA running unless the test primes it
        self.fifo = bytearray()
        m.hook_add(UC_HOOK_MEM_READ, self.read_fifo, begin=FIFO, end=FIFO)

    def call(self, name, *args):
        m = self.m
        m.reg_write(UC_RISCV_REG_SP, 0x140000)
        m.reg_write(UC_RISCV_REG_RA, 0x9800)
        for i, x in enumerate(args):
            m.reg_write(UC_RISCV_REG_A0+i, x)
        m.emu_start(SYMBOL[name], 0x9800, count=200000)
        self.assertEqual(m.reg_read(UC_RISCV_REG_PC), 0x9800, name)
        return m.reg_read(UC_RISCV_REG_A0)

    def read_fifo(self, m, access, addr, size, value, unused):
        self.assertGreaterEqual(len(self.fifo), size)
        m.mem_write(addr, bytes(self.fifo[:size]))
        del self.fifo[:size]

    def queue(self, bits, mode, pos, payload):
        self.fifo[:] = payload
        put(self.m, fmt+4, bits)
        put(self.m, stream+24, pos * (bits//8))
        put(self.m, stream+44, mode)
        put(self.m, USB+12, 3 << 16)
        put(self.m, USB+20, 1 << 16)
        put(self.m, USB+24, len(payload))

    def receive(self, bits, mode, pos, payload):
        self.queue(bits, mode, pos, payload)
        self.call('receive7', EP7, 0)
        self.assertFalse(self.fifo)
        self.assertEqual(self.m.mem_read(USB+14, 1), b'\x03')
        self.assertEqual(get(self.m, stream+24),
                         (pos * (bits//8) + len(payload)) % (WORDS * (bits//8)))

    def test_empty_and_oversized_packets(self):
        m = self.m
        put(m, EP7+4, 16)
        for payload in (b'', bytes(24)):
            with self.subTest(length=len(payload)):
                self.queue(32, 0, 20, payload)
                put(m, stream+60, 2000)
                self.call('receive7', EP7, 0)
                self.assertEqual(m.mem_read(USB+14, 1), b'\x03')
                self.assertEqual(get(m, USB+20) & (1 << 16), 0)
                self.assertEqual(get(m, stream+24), 80)
                self.assertEqual(get(m, stream+60), 2000)
                self.assertEqual(self.fifo, payload)

    def test_pcm_and_dop_unpack(self):
        for bits, mode in [(16,0),(24,0),(32,0),(24,1)]:
            with self.subTest(bits=bits, mode=mode):
                width = bits//8
                raw = bytes(range(1, 1 + 8*width))
                samples = [bytes(4-width)+raw[i:i+width] for i in range(0,len(raw),width)]
                expected = b''.join(samples[i ^ mode] for i in range(8))
                self.m.mem_write(buf, b'\x91'*40)
                self.receive(bits, mode, 0, raw)
                self.assertEqual(self.m.mem_read(buf,40), expected+b'\x91'*8)

    def first_pcm(self, bits, payload):
        m = self.m
        width = bits//8
        lead = 2*min(960, get(m, fmt)//125)
        self.queue(bits, 0, 0, payload)
        self.call('receive7', EP7, 0)
        self.assertFalse(self.fifo)
        self.assertEqual(get(m, stream+24), lead*width+len(payload))
        expanded = b''.join(bytes(4-width)+payload[i:i+width]
                            for i in range(0, len(payload), width))
        self.assertEqual(m.mem_read(buf, lead*4+len(expanded)), bytes(lead*4)+expanded)
        return buf+lead*4

    def test_first_packet_and_dma_alignment(self):
        m = self.m
        for hz in (44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000):
            for bits in (16, 24, 32):
                with self.subTest(hz=hz, bits=bits):
                    self.call('init_play', stream)
                    put(m, fmt, hz)
                    put(m, stream, 1)
                    put(m, stream+40, 254)
                    width = bits//8
                    start = self.first_pcm(bits, bytes(width*2)+bytes(range(1,width*10+1)))
                    self.assertEqual(get(m, stream+40), 2)
                    self.assertEqual(get(m, stream+48), 0)
                    opening = bytes(m.mem_read(start, 48))
                    self.assertNotEqual(opening[8:], bytes(40))
                    for fill in (2398, 2400, 3600, 4608):
                        put(m, stream+52, 1)
                        put(m, stream+24, fill*width)
                        self.call('ring_update', stream, fmt, buf)
                        self.assertEqual(get(m, stream+52), int(fill<2400))
                        if fill>=2400:
                            for channel in (2, 7):
                                self.assertEqual(get(m, 0x20020000+256*channel), buf)
                    self.assertEqual(m.mem_read(start, 48), opening)

    def test_384k_cold_start_through_ring_wrap(self):
        # 128 high-speed packets arrive during a 16 ms converter wake.
        # Follow the real write cursor, including the initial silent lead-in.
        m = self.m
        put(m, fmt, 384000)
        put(m, stream+40, 0)
        put(m, stream+52, 1)
        expected = bytearray(bytes(960*8))
        output = bytearray()
        for i in range(300):
            if i==128:
                put(m, stream, 1)
                put(m, stream+40, 2)
            raw = struct.pack('<96I', *range(i*96+1, (i+1)*96+1))
            expected.extend(raw)
            before = get(m, stream+24)
            self.queue(32, 0, before//4, raw)
            self.call('receive7', EP7, 0)
            self.assertFalse(self.fifo)
            written = (get(m, stream+24)-before)%(WORDS*4)
            self.assertEqual(written, 960*8+384 if i==0 else 0 if 5<=i<128 else 384)
            output.extend(m.mem_read(buf+before, written))
            self.assertEqual(get(m, stream+52), int(i<128))
        self.assertGreater(len(output), 3*WORDS*4)
        self.assertEqual(output, expected[:len(output)])

    def test_slow_wake_preserves_packet_order(self):
        m = self.m
        put(m, stream+40, 0)
        put(m, stream+52, 1)
        start = self.first_pcm(32, b'\x12'*48)
        self.assertEqual(get(m, stream+40), 1)
        delayed = bytearray()
        for i in range(125):
            raw = bytes([i+1])*(376+8*(i%2))
            delayed.extend(raw)
            self.queue(32, 0, 2400, raw)
            self.call('receive7', EP7, 0)
            self.assertFalse(self.fifo)
            self.assertEqual(get(m, stream+24), 2400*4)
            self.assertEqual(m.mem_read(start, 48), b'\x12'*48)

        put(m, stream, 1)
        put(m, stream+40, 2)
        pos = 2400
        for i in range(150):
            incoming = b'\x62'*(384-8*(i%2))
            delayed.extend(incoming)
            self.receive(32, 0, pos, incoming)
            self.assertEqual(m.mem_read(buf+4*pos, len(incoming)), delayed[:len(incoming)])
            del delayed[:len(incoming)]
            pos = (pos+len(incoming)//4)%WORDS
        self.assertEqual(get(m, stream+52), 0)
        self.call('reset_play', stream)
        put(m, stream, 1)
        self.first_pcm(32, b'\x43'*48)

    def test_packet_between_watchdog_and_shutdown(self):
        m = self.m
        m.mem_map(0x20140000, 0x20000)
        ops = gp-0x578
        for offset in (12, 16, 32, 36):
            put(m, ops+offset, SYMBOL['no_event'])
        put(m, stream, 1)
        put(m, stream+24, 4798*4)
        m.mem_write(buf, b'\xff'*(WORDS*4))
        self.call('playback_stalled', stream)
        self.assertEqual(get(m, stream+24), 0)
        payload = bytes(range(48))
        start = self.first_pcm(32, payload)
        cursor = get(m, stream+24)
        self.call('service_feedback', stream, gp-0x710, ops)
        self.assertEqual(get(m, stream+24), cursor)
        self.assertEqual(get(m, stream+40), 1)
        self.receive(32, 0, cursor//4, payload[::-1])
        self.assertEqual(m.mem_read(start, 96), payload+payload[::-1])

    def model_timer(self, *names):
        # Use a deterministic core counter for timeout boundaries and wrap.
        m = self.m
        put(m, 0x20002010, 1)  # 24 MHz
        self.cycles = 0xffff0000
        for name in names:
            addr, size = re.search(r'^ \.'+name+r'\s+0x(\w+)\s+0x(\w+)',
                                   (target/'firmware.map').read_text(), re.M).groups()
            start = int(addr, 16)
            for pc in range(start, start+int(size, 16), 2):
                ins = get(m, pc)
                if ins & 0xfffff07f == 0xb0002073:
                    reg = UC_RISCV_REG_ZERO+((ins>>7)&31)
                    put(m, pc, 0x13)
                    m.hook_add(UC_HOOK_CODE, lambda m,pc,n,rd: m.reg_write(rd,self.cycles & 0xffffffff),
                               reg, begin=pc, end=pc)

    def test_cold_status_stage(self):
        self.model_timer('standard_setup','pm_status')
        m = self.m
        put(m, gp-0x6f0, 2)
        put(m, gp+0x153d4, 1)
        put(m, gp-0x6f4, 0x121100)
        put(m, 0x121104, 3)
        m.mem_write(0x121000, struct.pack('<BBHHH', 1, 11, 2, 1, 0))
        put(m, USB+16, 1<<16)
        self.call('standard_setup', 0x121200, 0x121000)
        self.assertEqual(m.mem_read(SYMBOL['pcm_pending'], 1)[0], 1)
        self.assertEqual(get(m, USB+16)>>16, 1)
        self.call('pcm_status', 1)
        self.assertEqual(get(m, USB+16)>>16, 0x48)
        self.assertEqual(m.mem_read(SYMBOL['pcm_pending'], 1)[0], 0)

        put(m, USB+16, 1<<16)
        self.call('standard_setup', 0x121200, 0x121000)
        self.cycles += 39000*24-1
        self.call('pcm_status', 0)
        self.assertEqual(get(m, USB+16)>>16, 1)
        self.cycles += 1
        self.call('pcm_status', 0)
        self.assertEqual(get(m, USB+16)>>16, 0x48)

    def test_late_signal_resets_silence(self):
        for bits, mode in [(16,0),(24,0),(32,0),(32,2)]:
            with self.subTest(bits=bits, mode=mode):
                quiet = bytes([0x96 if mode==2 else 0]) * (12*(bits//8))
                put(self.m, stream+56, 0)
                put(self.m, stream+60, 2000)
                self.receive(bits, mode, 0, quiet[:-1]+b'\x21')
                self.assertEqual(get(self.m, stream+56), 0)
                self.assertEqual(get(self.m, stream+60), 0)
                put(self.m, stream+60, 2000)
                self.receive(bits, mode, 12, quiet)
                self.assertEqual(get(self.m, stream+56), 1)

    def test_long_silence(self):
        for n in (1,255,256,257,512,1536):
            for mode, marker in [(0,0),(2,0x96)]:
                with self.subTest(n=n, mode=mode):
                    self.m.mem_write(buf, bytes([marker])*(n*4)+b'\x12'*4)
                    self.assertEqual(self.call('is_silence',buf,n*4,mode),1)
                    self.m.mem_write(buf+n*4-1,b'\x11')
                    self.assertEqual(self.call('is_silence',buf,n*4,mode),0)

    def test_raw_dsd_packet(self):
        for pos in (32, WORDS-2):
            with self.subTest(pos=pos):
                start = buf + 4*pos
                raw = bytes(range(96))
                # The FIFO swaps channels, then DSD reverses each word.
                expected = b''.join(raw[i:i+8][::-1] for i in range(0,len(raw),8))
                self.m.mem_write(start-4,b'\xab\xbc\xcd\xde'*100)
                guard = bytes(self.m.mem_read(start+len(raw),16))
                self.receive(32,2,pos,raw)
                self.assertEqual(self.m.mem_read(start,len(raw)),expected)
                self.assertEqual(self.m.mem_read(start+len(raw),16),guard)
                if start+len(raw)>END:
                    self.assertEqual(self.m.mem_read(buf,len(raw)-8),expected[8:])

    def test_raw_dsd_dma(self):
        for hz, size in [(1411200,0x580),(2822400,0xb00)]:
            for pos, tail in [(20,b''),(WORDS-6,bytes(range(8)))]:
                with self.subTest(hz=hz, pos=pos):
                    m = self.m
                    self.queue(32,2,pos,tail)
                    put(m,stream,1)
                    put(m,stream+12,WORDS)
                    put(m,fmt,hz)
                    start = buf+4*pos
                    block = bytes(range(64))*(size//64)
                    raw = block+tail
                    guard = b'\x12\x34\x56\x78'
                    m.mem_write(start-4,guard+block+bytes(len(tail))+guard)
                    self.call('finish_out',7,stream,gp+0x153f0,hz,32,buf,0)
                    expected = b''.join(raw[i:i+4][::-1] for i in range(0,len(raw),4))
                    self.assertFalse(self.fifo)
                    self.assertEqual(m.mem_read(start-4,len(raw)+8),guard+expected+guard)
                    cursor = (4*pos+len(raw))%(4*WORDS)
                    self.assertEqual(get(m,stream+24),cursor)
                    self.assertEqual(get(m,0x20020008),buf+cursor)
                    if start+len(raw)>END:
                        self.assertEqual(m.mem_read(buf,cursor),expected[-cursor:])

    def test_independent_dac_volume(self):
        m = self.m
        p, ops, ctrl = 0x122000, gp-0x578, gp+0x153f0
        m.mem_write(fmt+34, struct.pack('<hh',-15360,0))
        m.mem_write(fmt+50, struct.pack('<hh',-7680,-1024))
        m.mem_write(fmt+180, struct.pack('<h',-6400))
        m.mem_write(fmt+194, struct.pack('<hh',-128,-384))
        def report(sub, value, tag=0x014c4f56):
            put(m, p+4, value | sub<<8)
            put(m, p+48, tag)
            self.call('volume_report', 0, p, 1)
        def levels():
            return get(m,ctrl+36),get(m,ctrl+40)
        report(0,1,0)
        report(1,4)
        self.assertEqual(levels(),(0,0))
        report(0,1)
        self.assertEqual(levels(),(111,113))  # -55 dB plus trim
        report(1,80)
        report(1,121)
        m.mem_write(ctrl+32,bytes([0]))
        self.call('preview_level', 90)
        self.assertEqual(levels(),(91,93))
        self.assertEqual(m.mem_read(ctrl+32,1),b'\x02')
        self.assertEqual(m.mem_read(SYMBOL['dac_level'],1)[0],81)
        self.call('preview_level',120)
        self.assertEqual(levels(),(255,255))
        self.call('preview_level',80)
        self.assertEqual(levels(),(81,83))
        for version in (1,2):
            for value, payload in [(0x201,0xf000),(0x202,0xfd00),(0x100,1),(0x100,0)]:
                n = 1 if value==0x100 else 2
                m.mem_write(p+32, struct.pack('<BBHHH',0x21,1,value,0xa00,n))
                self.call('class_v'+str(version),p,p+32)
                put(m,USB+24,n)
                put(m,USB+32,payload)
                self.call('control_a' if version==1 else 'control_b',stream,fmt,p,ctrl)
                self.assertEqual(levels(),(255,255) if payload==1 else (81,83))
                self.assertEqual(get(m,stream+20),0)
        self.assertEqual(m.mem_read(fmt+50,4),struct.pack('<HH',0xf000,0xfd00))
        key = gp+0x15e64
        put(m,key+4,43)
        self.call('button_release',key)
        self.assertEqual(levels(),(80,82))
        put(m,key+4,44)
        put(m,gp-0x734,9)
        self.call('button_repeat',key)
        self.assertEqual(levels(),(81,83))
        # Follow check_play through both real codec callbacks to the bus.
        writes=[]
        def i2c(m,pc,size,data):
            writes.append(tuple(m.reg_read(UC_RISCV_REG_A0+i) for i in range(3)))
            m.reg_write(UC_RISCV_REG_A0,0)
        pc=SYMBOL['dac_write']
        put(m,pc,0x8067)
        m.hook_add(UC_HOOK_CODE,i2c,begin=pc,end=pc)
        put(m,ops+4,1)
        put(m,ops+24,SYMBOL['set_pcm_gain'])
        put(m,ops+28,SYMBOL['set_dsd_gain'])
        put(m,stream,1)
        for mode, reg in [(0,0x90001),(1,0x70000),(2,0x70000)]:
            put(m,stream+44,mode)
            report(1,80)
            writes.clear()
            self.call('check_play',stream,ctrl,ops)
            self.assertEqual(writes,[(chip,reg+side,gain) for chip,gain in
                                     [(0x31,81),(0x33,83)] for side in (0,1)])
        report(1,120)
        self.assertEqual(levels(),(255,255))
        report(1,80)
        report(0,0)
        self.assertEqual(levels(),(107,83))
        report(1,0)
        self.assertEqual(levels(),(107,83))

    def test_volume_bounds(self):
        m = self.m
        key, offset = gp+0x15e64, gp+0x16656
        m.mem_write(fmt+34, struct.pack('<hh', -15360, 0))
        for button, louder, quieter, step in [(43, -64, -4096, 64), (44, -15296, -15360, -64)]:
            for levels in [(louder, quieter), (quieter, louder)]:
                with self.subTest(levels=levels, button=button):
                    put(m, key+4, button)
                    m.mem_write(fmt+50, struct.pack('<hh', *levels))
                    m.mem_write(offset, bytes(2))
                    self.call('button_release', key)
                    self.assertEqual(m.mem_read(offset, 2), struct.pack('<h', step))
                    put(m, gp-(0x730 if button==43 else 0x734), 9)
                    self.call('button_repeat', key)
                    self.assertEqual(m.mem_read(offset, 2), struct.pack('<h', step))

    def test_physical_volume(self):
        m = self.m
        key, offset = gp+0x15e64, gp+0x16656
        m.mem_write(fmt+34,struct.pack('<hh',-15360,0))
        m.mem_write(fmt+194,struct.pack('<hh',-128,-384))
        for left,right in [(-3072,-7680),(-7680,-3072),(-3072,-3072)]:
            for button,step in [(43,153),(44,-153)]:
                for action in ('button_release','button_repeat'):
                    with self.subTest(left=left,right=right,button=button,action=action):
                        put(m,key+4,button)
                        put(m,gp-(0x730 if button==43 else 0x734),9)
                        m.mem_write(fmt+50,struct.pack('<hh',left,right))
                        m.mem_write(offset,struct.pack('<h',-512))
                        self.call(action,key)
                        self.assertEqual(struct.unpack('<h',m.mem_read(offset,2))[0],-512+step)
                        self.assertEqual(get(m,gp+0x15414),(-left+128+512-step)//128)
                        self.assertEqual(get(m,gp+0x15418),(-right+384+512-step)//128)
                        self.assertEqual(m.mem_read(fmt+50,4),struct.pack('<hh',left,right))


if __name__=='__main__':
    unittest.main()
