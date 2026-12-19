
debug\cc_lt.elf:     file format binary


Disassembly of section .data:

00000000 <.data>:
   0:	7f 45                	jg     0x47
   2:	4c                   	dec    %esp
   3:	46                   	inc    %esi
   4:	01 01                	add    %eax,(%ecx)
   6:	01 00                	add    %eax,(%eax)
	...
  10:	02 00                	add    (%eax),%al
  12:	03 00                	add    (%eax),%eax
  14:	01 00                	add    %eax,(%eax)
  16:	00 00                	add    %al,(%eax)
  18:	33 02                	xor    (%edx),%eax
  1a:	10 00                	adc    %al,(%eax)
  1c:	34 00                	xor    $0x0,%al
	...
  26:	00 00                	add    %al,(%eax)
  28:	34 00                	xor    $0x0,%al
  2a:	20 00                	and    %al,(%eax)
  2c:	02 00                	add    (%eax),%al
  2e:	00 00                	add    %al,(%eax)
  30:	00 00                	add    %al,(%eax)
  32:	00 00                	add    %al,(%eax)
  34:	01 00                	add    %eax,(%eax)
	...
  3e:	10 00                	adc    %al,(%eax)
  40:	00 00                	add    %al,(%eax)
  42:	10 00                	adc    %al,(%eax)
  44:	87 02                	xchg   %eax,(%edx)
  46:	00 00                	add    %al,(%eax)
  48:	87 02                	xchg   %eax,(%edx)
  4a:	00 00                	add    %al,(%eax)
  4c:	07                   	pop    %es
  4d:	00 00                	add    %al,(%eax)
  4f:	00 00                	add    %al,(%eax)
  51:	10 00                	adc    %al,(%eax)
  53:	00 01                	add    %al,(%ecx)
  55:	00 00                	add    %al,(%eax)
  57:	00 87 02 00 00 00    	add    %al,0x2(%edi)
  5d:	00 16                	add    %dl,(%esi)
  5f:	00 00                	add    %al,(%eax)
  61:	00 16                	add    %dl,(%esi)
  63:	00 af 0c 00 00 c0    	add    %ch,-0x3ffffff4(%edi)
  69:	0c 01                	or     $0x1,%al
  6b:	00 07                	add    %al,(%edi)
  6d:	00 00                	add    %al,(%eax)
  6f:	00 01                	add    %al,(%ecx)
	...
  7d:	00 00                	add    %al,(%eax)
  7f:	00 55 89             	add    %dl,-0x77(%ebp)
  82:	e5 81                	in     $0x81,%eax
  84:	ec                   	in     (%dx),%al
  85:	30 00                	xor    %al,(%eax)
  87:	00 00                	add    %al,(%eax)
  89:	8d 45 f8             	lea    -0x8(%ebp),%eax
  8c:	50                   	push   %eax
  8d:	b8 28 00 00 00       	mov    $0x28,%eax
  92:	59                   	pop    %ecx
  93:	89 01                	mov    %eax,(%ecx)
  95:	8d 45 f8             	lea    -0x8(%ebp),%eax
  98:	83 c0 04             	add    $0x4,%eax
  9b:	50                   	push   %eax
  9c:	b8 41 00 00 00       	mov    $0x41,%eax
  a1:	59                   	pop    %ecx
  a2:	88 01                	mov    %al,(%ecx)
  a4:	8d 45 f8             	lea    -0x8(%ebp),%eax
  a7:	50                   	push   %eax
  a8:	8d 45 f8             	lea    -0x8(%ebp),%eax
  ab:	8b 00                	mov    (%eax),%eax
  ad:	50                   	push   %eax
  ae:	b8 02 00 00 00       	mov    $0x2,%eax
  b3:	59                   	pop    %ecx
  b4:	91                   	xchg   %eax,%ecx
  b5:	01 c8                	add    %ecx,%eax
  b7:	59                   	pop    %ecx
  b8:	89 01                	mov    %eax,(%ecx)
  ba:	8d 45 d4             	lea    -0x2c(%ebp),%eax
  bd:	50                   	push   %eax
  be:	b8 4f 02 10 00       	mov    $0x10024f,%eax
  c3:	50                   	push   %eax
  c4:	e8 27 07 06 00       	call   0x607f0
  c9:	83 c4 04             	add    $0x4,%esp
  cc:	59                   	pop    %ecx
  cd:	89 01                	mov    %eax,(%ecx)
  cf:	b8 55 02 10 00       	mov    $0x100255,%eax
  d4:	50                   	push   %eax
  d5:	b8 59 02 10 00       	mov    $0x100259,%eax
  da:	50                   	push   %eax
  db:	8b 44 24 00          	mov    0x0(%esp),%eax
  df:	8b 4c 24 04          	mov    0x4(%esp),%ecx
  e3:	89 44 24 04          	mov    %eax,0x4(%esp)
  e7:	89 4c 24 00          	mov    %ecx,0x0(%esp)
  eb:	e8 d0 07 06 00       	call   0x608c0
  f0:	83 c4 08             	add    $0x8,%esp
  f3:	50                   	push   %eax
  f4:	b8 00 00 00 00       	mov    $0x0,%eax
  f9:	59                   	pop    %ecx
  fa:	91                   	xchg   %eax,%ecx
  fb:	39 c8                	cmp    %ecx,%eax
  fd:	0f 9c c1             	setl   %cl
 100:	0f b6 c1             	movzbl %cl,%eax
 103:	85 c0                	test   %eax,%eax
 105:	0f 84 0c 00 00 00    	je     0x117
 10b:	8d 45 d4             	lea    -0x2c(%ebp),%eax
 10e:	50                   	push   %eax
 10f:	b8 01 00 00 00       	mov    $0x1,%eax
 114:	59                   	pop    %ecx
 115:	89 01                	mov    %eax,(%ecx)
 117:	b8 4f 02 10 00       	mov    $0x10024f,%eax
 11c:	50                   	push   %eax
 11d:	b8 5d 02 10 00       	mov    $0x10025d,%eax
 122:	50                   	push   %eax
 123:	b8 02 00 00 00       	mov    $0x2,%eax
 128:	50                   	push   %eax
 129:	8b 44 24 00          	mov    0x0(%esp),%eax
 12d:	8b 4c 24 08          	mov    0x8(%esp),%ecx
 131:	89 44 24 08          	mov    %eax,0x8(%esp)
 135:	89 4c 24 00          	mov    %ecx,0x0(%esp)
 139:	e8 b2 07 06 00       	call   0x608f0
 13e:	83 c4 0c             	add    $0xc,%esp
 141:	50                   	push   %eax
 142:	b8 00 00 00 00       	mov    $0x0,%eax
 147:	59                   	pop    %ecx
 148:	91                   	xchg   %eax,%ecx
 149:	39 c8                	cmp    %ecx,%eax
 14b:	0f 94 c1             	sete   %cl
 14e:	0f b6 c1             	movzbl %cl,%eax
 151:	85 c0                	test   %eax,%eax
 153:	0f 84 12 00 00 00    	je     0x16b
 159:	8d 45 d4             	lea    -0x2c(%ebp),%eax
 15c:	50                   	push   %eax
 15d:	8b 08                	mov    (%eax),%ecx
 15f:	51                   	push   %ecx
 160:	b8 0a 00 00 00       	mov    $0xa,%eax
 165:	59                   	pop    %ecx
 166:	01 c1                	add    %eax,%ecx
 168:	5a                   	pop    %edx
 169:	89 0a                	mov    %ecx,(%edx)
 16b:	8d 45 d8             	lea    -0x28(%ebp),%eax
 16e:	50                   	push   %eax
 16f:	b8 63 02 10 00       	mov    $0x100263,%eax
 174:	50                   	push   %eax
 175:	8d 45 f8             	lea    -0x8(%ebp),%eax
 178:	8b 00                	mov    (%eax),%eax
 17a:	50                   	push   %eax
 17b:	8d 45 f8             	lea    -0x8(%ebp),%eax
 17e:	83 c0 04             	add    $0x4,%eax
 181:	0f be 00             	movsbl (%eax),%eax
 184:	50                   	push   %eax
 185:	8b 45 d4             	mov    -0x2c(%ebp),%eax
 188:	50                   	push   %eax
 189:	8b 44 24 00          	mov    0x0(%esp),%eax
 18d:	8b 4c 24 10          	mov    0x10(%esp),%ecx
 191:	89 44 24 10          	mov    %eax,0x10(%esp)
 195:	89 4c 24 00          	mov    %ecx,0x0(%esp)
 199:	8b 44 24 04          	mov    0x4(%esp),%eax
 19d:	8b 4c 24 0c          	mov    0xc(%esp),%ecx
 1a1:	89 44 24 0c          	mov    %eax,0xc(%esp)
 1a5:	89 4c 24 04          	mov    %ecx,0x4(%esp)
 1a9:	e8 92 00 06 00       	call   0x60240
 1ae:	83 c4 14             	add    $0x14,%esp
 1b1:	8d 45 d8             	lea    -0x28(%ebp),%eax
 1b4:	50                   	push   %eax
 1b5:	b8 73 02 10 00       	mov    $0x100273,%eax
 1ba:	50                   	push   %eax
 1bb:	8b 44 24 00          	mov    0x0(%esp),%eax
 1bf:	8b 4c 24 04          	mov    0x4(%esp),%ecx
 1c3:	89 44 24 04          	mov    %eax,0x4(%esp)
 1c7:	89 4c 24 00          	mov    %ecx,0x0(%esp)
 1cb:	e8 70 07 06 00       	call   0x60940
 1d0:	83 c4 08             	add    $0x8,%esp
 1d3:	8d 45 d0             	lea    -0x30(%ebp),%eax
 1d6:	50                   	push   %eax
 1d7:	b8 77 02 10 00       	mov    $0x100277,%eax
 1dc:	50                   	push   %eax
 1dd:	b8 01 00 00 00       	mov    $0x1,%eax
 1e2:	50                   	push   %eax
 1e3:	b8 00 04 00 00       	mov    $0x400,%eax
 1e8:	59                   	pop    %ecx
 1e9:	91                   	xchg   %eax,%ecx
 1ea:	09 c8                	or     %ecx,%eax
 1ec:	50                   	push   %eax
 1ed:	59                   	pop    %ecx
 1ee:	5b                   	pop    %ebx
 1ef:	b8 05 00 00 00       	mov    $0x5,%eax
 1f4:	cd 81                	int    $0x81
 1f6:	59                   	pop    %ecx
 1f7:	89 01                	mov    %eax,(%ecx)
 1f9:	8b 45 d0             	mov    -0x30(%ebp),%eax
 1fc:	50                   	push   %eax
 1fd:	8d 45 d8             	lea    -0x28(%ebp),%eax
 200:	50                   	push   %eax
 201:	8d 45 d8             	lea    -0x28(%ebp),%eax
 204:	50                   	push   %eax
 205:	e8 e6 05 06 00       	call   0x607f0
 20a:	83 c4 04             	add    $0x4,%esp
 20d:	50                   	push   %eax
 20e:	5a                   	pop    %edx
 20f:	59                   	pop    %ecx
 210:	5b                   	pop    %ebx
 211:	b8 04 00 00 00       	mov    $0x4,%eax
 216:	cd 81                	int    $0x81
 218:	8b 45 d0             	mov    -0x30(%ebp),%eax
 21b:	50                   	push   %eax
 21c:	5b                   	pop    %ebx
 21d:	b8 06 00 00 00       	mov    $0x6,%eax
 222:	cd 81                	int    $0x81
 224:	b8 00 00 00 00       	mov    $0x0,%eax
 229:	89 ec                	mov    %ebp,%esp
 22b:	5d                   	pop    %ebp
 22c:	c3                   	ret    
 22d:	31 c0                	xor    %eax,%eax
 22f:	89 ec                	mov    %ebp,%esp
 231:	5d                   	pop    %ebp
 232:	c3                   	ret    
 233:	8b 04 24             	mov    (%esp),%eax
 236:	8d 44 24 04          	lea    0x4(%esp),%eax
 23a:	51                   	push   %ecx
 23b:	50                   	push   %eax
 23c:	e8 3f fe ff ff       	call   0x80
 241:	83 c4 08             	add    $0x8,%esp
 244:	89 c3                	mov    %eax,%ebx
 246:	b8 01 00 00 00       	mov    $0x1,%eax
 24b:	cd 81                	int    $0x81
 24d:	eb fe                	jmp    0x24d
 24f:	68 65 6c 6c 6f       	push   $0x6f6c6c65
 254:	00 61 62             	add    %ah,0x62(%ecx)
 257:	63 00                	arpl   %ax,(%eax)
 259:	61                   	popa   
 25a:	62 64 00 68          	bound  %esp,0x68(%eax,%eax,1)
 25e:	61                   	popa   
 25f:	6c                   	insb   (%dx),%es:(%edi)
 260:	6c                   	insb   (%dx),%es:(%edi)
 261:	6f                   	outsl  %ds:(%esi),(%dx)
 262:	00 78 3d             	add    %bh,0x3d(%eax)
 265:	25 64 20 63 3d       	and    $0x3d632064,%eax
 26a:	25 63 20 6e 3d       	and    $0x3d6e2063,%eax
 26f:	25 64 0a 00 6f       	and    $0x6f000a64,%eax
 274:	6b 0a 00             	imul   $0x0,(%edx),%ecx
 277:	2f                   	das    
 278:	74 6d                	je     0x2e7
 27a:	70 2f                	jo     0x2ab
 27c:	63 63 5f             	arpl   %sp,0x5f(%ebx)
 27f:	6c                   	insb   (%dx),%es:(%edi)
 280:	69 62 2e 74 78 74 00 	imul   $0x747874,0x2e(%edx),%esp
 287:	c3                   	ret    
 288:	cc                   	int3   
 289:	cc                   	int3   
 28a:	cc                   	int3   
 28b:	cc                   	int3   
 28c:	cc                   	int3   
 28d:	cc                   	int3   
 28e:	cc                   	int3   
 28f:	cc                   	int3   
 290:	cc                   	int3   
 291:	cc                   	int3   
 292:	cc                   	int3   
 293:	cc                   	int3   
 294:	cc                   	int3   
 295:	cc                   	int3   
 296:	cc                   	int3   
 297:	55                   	push   %ebp
 298:	53                   	push   %ebx
 299:	57                   	push   %edi
 29a:	56                   	push   %esi
 29b:	8b 4c 24 14          	mov    0x14(%esp),%ecx
 29f:	31 c0                	xor    %eax,%eax
 2a1:	85 c9                	test   %ecx,%ecx
 2a3:	0f 8e a3 00 00 00    	jle    0x34c
 2a9:	80 3d b0 0c 16 00 00 	cmpb   $0x0,0x160cb0
 2b0:	75 1b                	jne    0x2cd
 2b2:	c7 05 c0 0c 16 00 f8 	movl   $0xfff8,0x160cc0
 2b9:	ff 00 00 
 2bc:	c7 05 c4 0c 16 00 00 	movl   $0x0,0x160cc4
 2c3:	00 00 00 
 2c6:	c6 05 b0 0c 16 00 01 	movb   $0x1,0x160cb0
 2cd:	83 c1 07             	add    $0x7,%ecx
 2d0:	83 e1 f8             	and    $0xfffffff8,%ecx
 2d3:	8d 91 c8 0c 16 00    	lea    0x160cc8(%ecx),%edx
 2d9:	81 fa c0 0c 17 00    	cmp    $0x170cc0,%edx
 2df:	77 6b                	ja     0x34c
 2e1:	83 3d c4 0c 16 00 00 	cmpl   $0x0,0x160cc4
 2e8:	8b 35 c0 0c 16 00    	mov    0x160cc0,%esi
 2ee:	75 10                	jne    0x300
 2f0:	39 ce                	cmp    %ecx,%esi
 2f2:	72 0c                	jb     0x300
 2f4:	bf c0 0c 16 00       	mov    $0x160cc0,%edi
 2f9:	b8 c8 0c 16 00       	mov    $0x160cc8,%eax
 2fe:	eb 2e                	jmp    0x32e
 300:	bf c0 0c 16 00       	mov    $0x160cc0,%edi
 305:	90                   	nop
 306:	90                   	nop
 307:	8d 14 3e             	lea    (%esi,%edi,1),%edx
 30a:	8d 54 11 10          	lea    0x10(%ecx,%edx,1),%edx
 30e:	81 fa c0 0c 17 00    	cmp    $0x170cc0,%edx
 314:	77 36                	ja     0x34c
 316:	89 fb                	mov    %edi,%ebx
 318:	89 f5                	mov    %esi,%ebp
 31a:	8d 7c 3e 08          	lea    0x8(%esi,%edi,1),%edi
 31e:	83 7f 04 00          	cmpl   $0x0,0x4(%edi)
 322:	8b 37                	mov    (%edi),%esi
 324:	75 e1                	jne    0x307
 326:	39 ce                	cmp    %ecx,%esi
 328:	72 dd                	jb     0x307
 32a:	8d 44 1d 10          	lea    0x10(%ebp,%ebx,1),%eax
 32e:	8d 59 10             	lea    0x10(%ecx),%ebx
 331:	39 de                	cmp    %ebx,%esi
 333:	72 10                	jb     0x345
 335:	29 ce                	sub    %ecx,%esi
 337:	83 c6 f8             	add    $0xfffffff8,%esi
 33a:	89 32                	mov    %esi,(%edx)
 33c:	c7 42 04 00 00 00 00 	movl   $0x0,0x4(%edx)
 343:	89 0f                	mov    %ecx,(%edi)
 345:	c7 47 04 01 00 00 00 	movl   $0x1,0x4(%edi)
 34c:	5e                   	pop    %esi
 34d:	5f                   	pop    %edi
 34e:	5b                   	pop    %ebx
 34f:	5d                   	pop    %ebp
 350:	c3                   	ret    
 351:	90                   	nop
 352:	90                   	nop
 353:	90                   	nop
 354:	90                   	nop
 355:	90                   	nop
 356:	90                   	nop
 357:	56                   	push   %esi
 358:	8b 44 24 08          	mov    0x8(%esp),%eax
 35c:	85 c0                	test   %eax,%eax
 35e:	74 3a                	je     0x39a
 360:	f6 05 b0 0c 16 00 01 	testb  $0x1,0x160cb0
 367:	74 31                	je     0x39a
 369:	8d 48 f8             	lea    -0x8(%eax),%ecx
 36c:	81 f9 c0 0c 16 00    	cmp    $0x160cc0,%ecx
 372:	72 26                	jb     0x39a
 374:	81 f9 c0 0c 17 00    	cmp    $0x170cc0,%ecx
 37a:	73 1e                	jae    0x39a
 37c:	c7 40 fc 00 00 00 00 	movl   $0x0,-0x4(%eax)
 383:	8b 50 f8             	mov    -0x8(%eax),%edx
 386:	8d 74 10 08          	lea    0x8(%eax,%edx,1),%esi
 38a:	81 fe c0 0c 17 00    	cmp    $0x170cc0,%esi
 390:	77 08                	ja     0x39a
 392:	01 d0                	add    %edx,%eax
 394:	83 78 04 00          	cmpl   $0x0,0x4(%eax)
 398:	74 02                	je     0x39c
 39a:	5e                   	pop    %esi
 39b:	c3                   	ret    
 39c:	8b 00                	mov    (%eax),%eax
 39e:	8d 44 02 08          	lea    0x8(%edx,%eax,1),%eax
 3a2:	89 01                	mov    %eax,(%ecx)
 3a4:	5e                   	pop    %esi
 3a5:	c3                   	ret    
 3a6:	90                   	nop
 3a7:	55                   	push   %ebp
 3a8:	53                   	push   %ebx
 3a9:	57                   	push   %edi
 3aa:	56                   	push   %esi
 3ab:	50                   	push   %eax
 3ac:	8b 6c 24 1c          	mov    0x1c(%esp),%ebp
 3b0:	0f af 6c 24 18       	imul   0x18(%esp),%ebp
 3b5:	31 c0                	xor    %eax,%eax
 3b7:	85 ed                	test   %ebp,%ebp
 3b9:	0f 8e f3 00 00 00    	jle    0x4b2
 3bf:	80 3d b0 0c 16 00 00 	cmpb   $0x0,0x160cb0
 3c6:	75 1b                	jne    0x3e3
 3c8:	c7 05 c0 0c 16 00 f8 	movl   $0xfff8,0x160cc0
 3cf:	ff 00 00 
 3d2:	c7 05 c4 0c 16 00 00 	movl   $0x0,0x160cc4
 3d9:	00 00 00 
 3dc:	c6 05 b0 0c 16 00 01 	movb   $0x1,0x160cb0
 3e3:	8d 55 07             	lea    0x7(%ebp),%edx
 3e6:	83 e2 f8             	and    $0xfffffff8,%edx
 3e9:	8d b2 c8 0c 16 00    	lea    0x160cc8(%edx),%esi
 3ef:	81 fe c0 0c 17 00    	cmp    $0x170cc0,%esi
 3f5:	0f 87 b7 00 00 00    	ja     0x4b2
 3fb:	83 3d c4 0c 16 00 00 	cmpl   $0x0,0x160cc4
 402:	8b 0d c0 0c 16 00    	mov    0x160cc0,%ecx
 408:	75 10                	jne    0x41a
 40a:	39 d1                	cmp    %edx,%ecx
 40c:	72 0c                	jb     0x41a
 40e:	bb c0 0c 16 00       	mov    $0x160cc0,%ebx
 413:	b8 c8 0c 16 00       	mov    $0x160cc8,%eax
 418:	eb 36                	jmp    0x450
 41a:	89 2c 24             	mov    %ebp,(%esp)
 41d:	bb c0 0c 16 00       	mov    $0x160cc0,%ebx
 422:	90                   	nop
 423:	90                   	nop
 424:	90                   	nop
 425:	90                   	nop
 426:	90                   	nop
 427:	89 cf                	mov    %ecx,%edi
 429:	01 d9                	add    %ebx,%ecx
 42b:	8d 74 0a 10          	lea    0x10(%edx,%ecx,1),%esi
 42f:	81 fe c0 0c 17 00    	cmp    $0x170cc0,%esi
 435:	77 79                	ja     0x4b0
 437:	89 dd                	mov    %ebx,%ebp
 439:	8d 5c 1f 08          	lea    0x8(%edi,%ebx,1),%ebx
 43d:	83 7b 04 00          	cmpl   $0x0,0x4(%ebx)
 441:	8b 0b                	mov    (%ebx),%ecx
 443:	75 e2                	jne    0x427
 445:	39 d1                	cmp    %edx,%ecx
 447:	72 de                	jb     0x427
 449:	8d 44 2f 10          	lea    0x10(%edi,%ebp,1),%eax
 44d:	8b 2c 24             	mov    (%esp),%ebp
 450:	8d 7a 10             	lea    0x10(%edx),%edi
 453:	39 f9                	cmp    %edi,%ecx
 455:	72 10                	jb     0x467
 457:	29 d1                	sub    %edx,%ecx
 459:	83 c1 f8             	add    $0xfffffff8,%ecx
 45c:	89 0e                	mov    %ecx,(%esi)
 45e:	c7 46 04 00 00 00 00 	movl   $0x0,0x4(%esi)
 465:	89 13                	mov    %edx,(%ebx)
 467:	c7 43 04 01 00 00 00 	movl   $0x1,0x4(%ebx)
 46e:	85 ed                	test   %ebp,%ebp
 470:	7e 40                	jle    0x4b2
 472:	89 ea                	mov    %ebp,%edx
 474:	83 e2 07             	and    $0x7,%edx
 477:	31 f6                	xor    %esi,%esi
 479:	83 fd 08             	cmp    $0x8,%ebp
 47c:	72 1f                	jb     0x49d
 47e:	83 e5 f8             	and    $0xfffffff8,%ebp
 481:	31 f6                	xor    %esi,%esi
 483:	90                   	nop
 484:	90                   	nop
 485:	90                   	nop
 486:	90                   	nop
 487:	c7 04 30 00 00 00 00 	movl   $0x0,(%eax,%esi,1)
 48e:	c7 44 30 04 00 00 00 	movl   $0x0,0x4(%eax,%esi,1)
 495:	00 
 496:	83 c6 08             	add    $0x8,%esi
 499:	39 f5                	cmp    %esi,%ebp
 49b:	75 ea                	jne    0x487
 49d:	85 d2                	test   %edx,%edx
 49f:	74 11                	je     0x4b2
 4a1:	01 c6                	add    %eax,%esi
 4a3:	90                   	nop
 4a4:	90                   	nop
 4a5:	90                   	nop
 4a6:	90                   	nop
 4a7:	c6 06 00             	movb   $0x0,(%esi)
 4aa:	46                   	inc    %esi
 4ab:	4a                   	dec    %edx
 4ac:	75 f9                	jne    0x4a7
 4ae:	eb 02                	jmp    0x4b2
 4b0:	31 c0                	xor    %eax,%eax
 4b2:	83 c4 04             	add    $0x4,%esp
 4b5:	5e                   	pop    %esi
 4b6:	5f                   	pop    %edi
 4b7:	5b                   	pop    %ebx
 4b8:	5d                   	pop    %ebp
 4b9:	c3                   	ret    
 4ba:	90                   	nop
 4bb:	90                   	nop
 4bc:	90                   	nop
 4bd:	90                   	nop
 4be:	90                   	nop
 4bf:	90                   	nop
 4c0:	90                   	nop
 4c1:	90                   	nop
 4c2:	90                   	nop
 4c3:	90                   	nop
 4c4:	90                   	nop
 4c5:	90                   	nop
 4c6:	90                   	nop
 4c7:	56                   	push   %esi
 4c8:	83 ec 14             	sub    $0x14,%esp
 4cb:	8b 54 24 20          	mov    0x20(%esp),%edx
 4cf:	8b 74 24 1c          	mov    0x1c(%esp),%esi
 4d3:	89 34 24             	mov    %esi,(%esp)
 4d6:	c7 44 24 04 00 00 00 	movl   $0x40000000,0x4(%esp)
 4dd:	40 
 4de:	c7 44 24 08 00 00 00 	movl   $0x0,0x8(%esp)
 4e5:	00 
 4e6:	c7 44 24 0c ff ff ff 	movl   $0xffffffff,0xc(%esp)
 4ed:	ff 
 4ee:	8d 44 24 24          	lea    0x24(%esp),%eax
 4f2:	89 44 24 10          	mov    %eax,0x10(%esp)
 4f6:	89 e1                	mov    %esp,%ecx
 4f8:	50                   	push   %eax
 4f9:	e8 19 00 00 00       	call   0x517
 4fe:	83 c4 04             	add    $0x4,%esp
 501:	8b 44 24 08          	mov    0x8(%esp),%eax
 505:	c6 04 06 00          	movb   $0x0,(%esi,%eax,1)
 509:	83 c4 14             	add    $0x14,%esp
 50c:	5e                   	pop    %esi
 50d:	c3                   	ret    
 50e:	90                   	nop
 50f:	90                   	nop
 510:	90                   	nop
 511:	90                   	nop
 512:	90                   	nop
 513:	90                   	nop
 514:	90                   	nop
 515:	90                   	nop
 516:	90                   	nop
 517:	55                   	push   %ebp
 518:	53                   	push   %ebx
 519:	57                   	push   %edi
 51a:	56                   	push   %esi
 51b:	83 ec 20             	sub    $0x20,%esp
 51e:	89 cd                	mov    %ecx,%ebp
 520:	8b 74 24 34          	mov    0x34(%esp),%esi
 524:	8d 41 08             	lea    0x8(%ecx),%eax
 527:	89 44 24 04          	mov    %eax,0x4(%esp)
 52b:	89 4c 24 08          	mov    %ecx,0x8(%esp)
 52f:	eb 14                	jmp    0x545
 531:	89 74 24 18          	mov    %esi,0x18(%esp)
 535:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 539:	8b 74 24 1c          	mov    0x1c(%esp),%esi
 53d:	83 c6 04             	add    $0x4,%esi
 540:	8b 54 24 18          	mov    0x18(%esp),%edx
 544:	42                   	inc    %edx
 545:	0f b6 02             	movzbl (%edx),%eax
 548:	83 f8 25             	cmp    $0x25,%eax
 54b:	74 2a                	je     0x577
 54d:	85 c0                	test   %eax,%eax
 54f:	0f 84 cd 04 00 00    	je     0xa22
 555:	89 d7                	mov    %edx,%edi
 557:	88 44 24 0c          	mov    %al,0xc(%esp)
 55b:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 55e:	85 db                	test   %ebx,%ebx
 560:	78 5a                	js     0x5bc
 562:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 566:	ba 01 00 00 00       	mov    $0x1,%edx
 56b:	b8 04 00 00 00       	mov    $0x4,%eax
 570:	cd 81                	int    $0x81
 572:	eb 56                	jmp    0x5ca
 574:	90                   	nop
 575:	90                   	nop
 576:	90                   	nop
 577:	0f be 4a 01          	movsbl 0x1(%edx),%ecx
 57b:	85 c9                	test   %ecx,%ecx
 57d:	0f 84 9f 04 00 00    	je     0xa22
 583:	42                   	inc    %edx
 584:	8d 41 9d             	lea    -0x63(%ecx),%eax
 587:	83 f8 15             	cmp    $0x15,%eax
 58a:	77 4c                	ja     0x5d8
 58c:	ff 24 85 50 0c 16 00 	jmp    *0x160c50(,%eax,4)
 593:	89 d7                	mov    %edx,%edi
 595:	0f b6 06             	movzbl (%esi),%eax
 598:	88 44 24 0c          	mov    %al,0xc(%esp)
 59c:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 59f:	85 db                	test   %ebx,%ebx
 5a1:	0f 88 0d 02 00 00    	js     0x7b4
 5a7:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 5ab:	ba 01 00 00 00       	mov    $0x1,%edx
 5b0:	b8 04 00 00 00       	mov    $0x4,%eax
 5b5:	cd 81                	int    $0x81
 5b7:	e9 06 02 00 00       	jmp    0x7c2
 5bc:	8b 4d 08             	mov    0x8(%ebp),%ecx
 5bf:	3b 4d 04             	cmp    0x4(%ebp),%ecx
 5c2:	7d 0c                	jge    0x5d0
 5c4:	8b 55 00             	mov    0x0(%ebp),%edx
 5c7:	88 04 0a             	mov    %al,(%edx,%ecx,1)
 5ca:	8b 44 24 04          	mov    0x4(%esp),%eax
 5ce:	ff 00                	incl   (%eax)
 5d0:	89 fa                	mov    %edi,%edx
 5d2:	42                   	inc    %edx
 5d3:	e9 6d ff ff ff       	jmp    0x545
 5d8:	83 f9 25             	cmp    $0x25,%ecx
 5db:	75 29                	jne    0x606
 5dd:	c6 44 24 0c 25       	movb   $0x25,0xc(%esp)
 5e2:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 5e5:	85 db                	test   %ebx,%ebx
 5e7:	0f 88 30 03 00 00    	js     0x91d
 5ed:	89 d7                	mov    %edx,%edi
 5ef:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 5f3:	ba 01 00 00 00       	mov    $0x1,%edx
 5f8:	b8 04 00 00 00       	mov    $0x4,%eax
 5fd:	cd 81                	int    $0x81
 5ff:	89 fa                	mov    %edi,%edx
 601:	e9 26 03 00 00       	jmp    0x92c
 606:	c6 44 24 0c 25       	movb   $0x25,0xc(%esp)
 60b:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 60e:	85 db                	test   %ebx,%ebx
 610:	0f 88 48 01 00 00    	js     0x75e
 616:	89 54 24 18          	mov    %edx,0x18(%esp)
 61a:	89 cf                	mov    %ecx,%edi
 61c:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 620:	ba 01 00 00 00       	mov    $0x1,%edx
 625:	b8 04 00 00 00       	mov    $0x4,%eax
 62a:	cd 81                	int    $0x81
 62c:	89 f9                	mov    %edi,%ecx
 62e:	8b 54 24 18          	mov    0x18(%esp),%edx
 632:	e9 3a 01 00 00       	jmp    0x771
 637:	89 54 24 18          	mov    %edx,0x18(%esp)
 63b:	8b 2e                	mov    (%esi),%ebp
 63d:	85 ed                	test   %ebp,%ebp
 63f:	89 74 24 1c          	mov    %esi,0x1c(%esp)
 643:	0f 88 87 01 00 00    	js     0x7d0
 649:	0f 84 e9 02 00 00    	je     0x938
 64f:	31 f6                	xor    %esi,%esi
 651:	bb cd cc cc cc       	mov    $0xcccccccd,%ebx
 656:	90                   	nop
 657:	89 e8                	mov    %ebp,%eax
 659:	f7 e3                	mul    %ebx
 65b:	c1 ea 03             	shr    $0x3,%edx
 65e:	8d 04 12             	lea    (%edx,%edx,1),%eax
 661:	8d 04 80             	lea    (%eax,%eax,4),%eax
 664:	89 e9                	mov    %ebp,%ecx
 666:	29 c1                	sub    %eax,%ecx
 668:	80 c9 30             	or     $0x30,%cl
 66b:	88 4c 34 0c          	mov    %cl,0xc(%esp,%esi,1)
 66f:	46                   	inc    %esi
 670:	83 fd 09             	cmp    $0x9,%ebp
 673:	89 d5                	mov    %edx,%ebp
 675:	77 e0                	ja     0x657
 677:	e9 c6 02 00 00       	jmp    0x942
 67c:	89 54 24 18          	mov    %edx,0x18(%esp)
 680:	89 74 24 1c          	mov    %esi,0x1c(%esp)
 684:	8b 06                	mov    (%esi),%eax
 686:	85 c0                	test   %eax,%eax
 688:	b9 a8 0c 16 00       	mov    $0x160ca8,%ecx
 68d:	74 02                	je     0x691
 68f:	89 c1                	mov    %eax,%ecx
 691:	ba ff ff ff ff       	mov    $0xffffffff,%edx
 696:	31 f6                	xor    %esi,%esi
 698:	90                   	nop
 699:	90                   	nop
 69a:	90                   	nop
 69b:	90                   	nop
 69c:	90                   	nop
 69d:	90                   	nop
 69e:	90                   	nop
 69f:	90                   	nop
 6a0:	90                   	nop
 6a1:	90                   	nop
 6a2:	90                   	nop
 6a3:	90                   	nop
 6a4:	90                   	nop
 6a5:	90                   	nop
 6a6:	90                   	nop
 6a7:	89 f0                	mov    %esi,%eax
 6a9:	80 7c 11 01 00       	cmpb   $0x0,0x1(%ecx,%edx,1)
 6ae:	8d 52 01             	lea    0x1(%edx),%edx
 6b1:	8d 76 01             	lea    0x1(%esi),%esi
 6b4:	75 f1                	jne    0x6a7
 6b6:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 6b9:	85 db                	test   %ebx,%ebx
 6bb:	0f 88 38 01 00 00    	js     0x7f9
 6c1:	b8 04 00 00 00       	mov    $0x4,%eax
 6c6:	cd 81                	int    $0x81
 6c8:	8b 44 24 04          	mov    0x4(%esp),%eax
 6cc:	01 10                	add    %edx,(%eax)
 6ce:	e9 66 fe ff ff       	jmp    0x539
 6d3:	89 54 24 18          	mov    %edx,0x18(%esp)
 6d7:	89 74 24 1c          	mov    %esi,0x1c(%esp)
 6db:	8b 0e                	mov    (%esi),%ecx
 6dd:	85 c9                	test   %ecx,%ecx
 6df:	0f 84 8c 01 00 00    	je     0x871
 6e5:	31 f6                	xor    %esi,%esi
 6e7:	bd cd cc cc cc       	mov    $0xcccccccd,%ebp
 6ec:	90                   	nop
 6ed:	90                   	nop
 6ee:	90                   	nop
 6ef:	90                   	nop
 6f0:	90                   	nop
 6f1:	90                   	nop
 6f2:	90                   	nop
 6f3:	90                   	nop
 6f4:	90                   	nop
 6f5:	90                   	nop
 6f6:	90                   	nop
 6f7:	89 c8                	mov    %ecx,%eax
 6f9:	f7 e5                	mul    %ebp
 6fb:	c1 ea 03             	shr    $0x3,%edx
 6fe:	8d 04 12             	lea    (%edx,%edx,1),%eax
 701:	8d 04 80             	lea    (%eax,%eax,4),%eax
 704:	89 cb                	mov    %ecx,%ebx
 706:	29 c3                	sub    %eax,%ebx
 708:	80 cb 30             	or     $0x30,%bl
 70b:	88 5c 34 0c          	mov    %bl,0xc(%esp,%esi,1)
 70f:	46                   	inc    %esi
 710:	83 f9 09             	cmp    $0x9,%ecx
 713:	89 d1                	mov    %edx,%ecx
 715:	77 e0                	ja     0x6f7
 717:	e9 5f 01 00 00       	jmp    0x87b
 71c:	89 f0                	mov    %esi,%eax
 71e:	89 d6                	mov    %edx,%esi
 720:	89 44 24 1c          	mov    %eax,0x1c(%esp)
 724:	8b 00                	mov    (%eax),%eax
 726:	85 c0                	test   %eax,%eax
 728:	0f 84 94 01 00 00    	je     0x8c2
 72e:	31 ed                	xor    %ebp,%ebp
 730:	eb 1d                	jmp    0x74f
 732:	90                   	nop
 733:	90                   	nop
 734:	90                   	nop
 735:	90                   	nop
 736:	90                   	nop
 737:	83 c1 57             	add    $0x57,%ecx
 73a:	88 4c 2c 0c          	mov    %cl,0xc(%esp,%ebp,1)
 73e:	45                   	inc    %ebp
 73f:	89 c1                	mov    %eax,%ecx
 741:	c1 e9 04             	shr    $0x4,%ecx
 744:	83 f8 0f             	cmp    $0xf,%eax
 747:	89 c8                	mov    %ecx,%eax
 749:	0f 86 a6 01 00 00    	jbe    0x8f5
 74f:	89 c1                	mov    %eax,%ecx
 751:	83 e1 0f             	and    $0xf,%ecx
 754:	83 f9 0a             	cmp    $0xa,%ecx
 757:	73 de                	jae    0x737
 759:	83 c9 30             	or     $0x30,%ecx
 75c:	eb dc                	jmp    0x73a
 75e:	8b 45 08             	mov    0x8(%ebp),%eax
 761:	3b 45 04             	cmp    0x4(%ebp),%eax
 764:	7d 31                	jge    0x797
 766:	89 cf                	mov    %ecx,%edi
 768:	8b 4d 00             	mov    0x0(%ebp),%ecx
 76b:	c6 04 01 25          	movb   $0x25,(%ecx,%eax,1)
 76f:	89 f9                	mov    %edi,%ecx
 771:	8b 45 08             	mov    0x8(%ebp),%eax
 774:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 777:	40                   	inc    %eax
 778:	89 45 08             	mov    %eax,0x8(%ebp)
 77b:	88 4c 24 0c          	mov    %cl,0xc(%esp)
 77f:	85 db                	test   %ebx,%ebx
 781:	78 14                	js     0x797
 783:	89 d7                	mov    %edx,%edi
 785:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 789:	ba 01 00 00 00       	mov    $0x1,%edx
 78e:	b8 04 00 00 00       	mov    $0x4,%eax
 793:	cd 81                	int    $0x81
 795:	eb 0f                	jmp    0x7a6
 797:	3b 45 04             	cmp    0x4(%ebp),%eax
 79a:	7d 12                	jge    0x7ae
 79c:	89 d7                	mov    %edx,%edi
 79e:	89 ca                	mov    %ecx,%edx
 7a0:	8b 4d 00             	mov    0x0(%ebp),%ecx
 7a3:	88 14 01             	mov    %dl,(%ecx,%eax,1)
 7a6:	8b 44 24 04          	mov    0x4(%esp),%eax
 7aa:	ff 00                	incl   (%eax)
 7ac:	89 fa                	mov    %edi,%edx
 7ae:	42                   	inc    %edx
 7af:	e9 91 fd ff ff       	jmp    0x545
 7b4:	8b 4d 08             	mov    0x8(%ebp),%ecx
 7b7:	3b 4d 04             	cmp    0x4(%ebp),%ecx
 7ba:	7d 0c                	jge    0x7c8
 7bc:	8b 55 00             	mov    0x0(%ebp),%edx
 7bf:	88 04 0a             	mov    %al,(%edx,%ecx,1)
 7c2:	8b 44 24 04          	mov    0x4(%esp),%eax
 7c6:	ff 00                	incl   (%eax)
 7c8:	83 c6 04             	add    $0x4,%esi
 7cb:	e9 00 fe ff ff       	jmp    0x5d0
 7d0:	c6 44 24 0c 2d       	movb   $0x2d,0xc(%esp)
 7d5:	8b 44 24 08          	mov    0x8(%esp),%eax
 7d9:	8b 58 0c             	mov    0xc(%eax),%ebx
 7dc:	85 db                	test   %ebx,%ebx
 7de:	0f 88 ae 01 00 00    	js     0x992
 7e4:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 7e8:	ba 01 00 00 00       	mov    $0x1,%edx
 7ed:	b8 04 00 00 00       	mov    $0x4,%eax
 7f2:	cd 81                	int    $0x81
 7f4:	e9 a7 01 00 00       	jmp    0x9a0
 7f9:	8b 75 08             	mov    0x8(%ebp),%esi
 7fc:	01 d6                	add    %edx,%esi
 7fe:	3b 75 04             	cmp    0x4(%ebp),%esi
 801:	0f 8f 32 fd ff ff    	jg     0x539
 807:	85 d2                	test   %edx,%edx
 809:	74 5b                	je     0x866
 80b:	31 f6                	xor    %esi,%esi
 80d:	83 fa 01             	cmp    $0x1,%edx
 810:	74 3a                	je     0x84c
 812:	83 e0 fe             	and    $0xfffffffe,%eax
 815:	31 f6                	xor    %esi,%esi
 817:	0f b6 1c 31          	movzbl (%ecx,%esi,1),%ebx
 81b:	8b 7c 24 08          	mov    0x8(%esp),%edi
 81f:	8b 2f                	mov    (%edi),%ebp
 821:	8b 7c 24 08          	mov    0x8(%esp),%edi
 825:	03 6f 08             	add    0x8(%edi),%ebp
 828:	88 1c 2e             	mov    %bl,(%esi,%ebp,1)
 82b:	8b 7c 24 08          	mov    0x8(%esp),%edi
 82f:	8b 2f                	mov    (%edi),%ebp
 831:	8b 7c 24 08          	mov    0x8(%esp),%edi
 835:	03 6f 08             	add    0x8(%edi),%ebp
 838:	0f b6 5c 31 01       	movzbl 0x1(%ecx,%esi,1),%ebx
 83d:	88 5c 2e 01          	mov    %bl,0x1(%esi,%ebp,1)
 841:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 845:	83 c6 02             	add    $0x2,%esi
 848:	39 f0                	cmp    %esi,%eax
 84a:	75 cb                	jne    0x817
 84c:	f6 c2 01             	test   $0x1,%dl
 84f:	74 0d                	je     0x85e
 851:	0f b6 04 31          	movzbl (%ecx,%esi,1),%eax
 855:	8b 4d 00             	mov    0x0(%ebp),%ecx
 858:	03 75 08             	add    0x8(%ebp),%esi
 85b:	88 04 31             	mov    %al,(%ecx,%esi,1)
 85e:	8b 44 24 04          	mov    0x4(%esp),%eax
 862:	03 10                	add    (%eax),%edx
 864:	89 d6                	mov    %edx,%esi
 866:	8b 44 24 04          	mov    0x4(%esp),%eax
 86a:	89 30                	mov    %esi,(%eax)
 86c:	e9 c8 fc ff ff       	jmp    0x539
 871:	c6 44 24 0c 30       	movb   $0x30,0xc(%esp)
 876:	be 01 00 00 00       	mov    $0x1,%esi
 87b:	8d 4c 24 03          	lea    0x3(%esp),%ecx
 87f:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 883:	eb 1c                	jmp    0x8a1
 885:	90                   	nop
 886:	90                   	nop
 887:	ba 01 00 00 00       	mov    $0x1,%edx
 88c:	b8 04 00 00 00       	mov    $0x4,%eax
 891:	cd 81                	int    $0x81
 893:	8b 44 24 04          	mov    0x4(%esp),%eax
 897:	ff 00                	incl   (%eax)
 899:	85 f6                	test   %esi,%esi
 89b:	0f 84 98 fc ff ff    	je     0x539
 8a1:	0f b6 44 34 0b       	movzbl 0xb(%esp,%esi,1),%eax
 8a6:	4e                   	dec    %esi
 8a7:	88 44 24 03          	mov    %al,0x3(%esp)
 8ab:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 8ae:	85 db                	test   %ebx,%ebx
 8b0:	79 d5                	jns    0x887
 8b2:	8b 7d 08             	mov    0x8(%ebp),%edi
 8b5:	3b 7d 04             	cmp    0x4(%ebp),%edi
 8b8:	7d df                	jge    0x899
 8ba:	8b 55 00             	mov    0x0(%ebp),%edx
 8bd:	88 04 3a             	mov    %al,(%edx,%edi,1)
 8c0:	eb d1                	jmp    0x893
 8c2:	c6 44 24 0c 30       	movb   $0x30,0xc(%esp)
 8c7:	bd 01 00 00 00       	mov    $0x1,%ebp
 8cc:	eb 27                	jmp    0x8f5
 8ce:	90                   	nop
 8cf:	90                   	nop
 8d0:	90                   	nop
 8d1:	90                   	nop
 8d2:	90                   	nop
 8d3:	90                   	nop
 8d4:	90                   	nop
 8d5:	90                   	nop
 8d6:	90                   	nop
 8d7:	8d 4c 24 03          	lea    0x3(%esp),%ecx
 8db:	ba 01 00 00 00       	mov    $0x1,%edx
 8e0:	b8 04 00 00 00       	mov    $0x4,%eax
 8e5:	cd 81                	int    $0x81
 8e7:	8b 44 24 04          	mov    0x4(%esp),%eax
 8eb:	ff 00                	incl   (%eax)
 8ed:	85 ed                	test   %ebp,%ebp
 8ef:	0f 84 3c fc ff ff    	je     0x531
 8f5:	0f b6 44 2c 0b       	movzbl 0xb(%esp,%ebp,1),%eax
 8fa:	4d                   	dec    %ebp
 8fb:	88 44 24 03          	mov    %al,0x3(%esp)
 8ff:	8b 54 24 08          	mov    0x8(%esp),%edx
 903:	8b 5a 0c             	mov    0xc(%edx),%ebx
 906:	85 db                	test   %ebx,%ebx
 908:	79 cd                	jns    0x8d7
 90a:	8b 4a 08             	mov    0x8(%edx),%ecx
 90d:	3b 4a 04             	cmp    0x4(%edx),%ecx
 910:	7d db                	jge    0x8ed
 912:	8b 54 24 08          	mov    0x8(%esp),%edx
 916:	8b 12                	mov    (%edx),%edx
 918:	88 04 0a             	mov    %al,(%edx,%ecx,1)
 91b:	eb ca                	jmp    0x8e7
 91d:	8b 45 08             	mov    0x8(%ebp),%eax
 920:	3b 45 04             	cmp    0x4(%ebp),%eax
 923:	7d 0d                	jge    0x932
 925:	8b 4d 00             	mov    0x0(%ebp),%ecx
 928:	c6 04 01 25          	movb   $0x25,(%ecx,%eax,1)
 92c:	8b 44 24 04          	mov    0x4(%esp),%eax
 930:	ff 00                	incl   (%eax)
 932:	42                   	inc    %edx
 933:	e9 0d fc ff ff       	jmp    0x545
 938:	c6 44 24 0c 30       	movb   $0x30,0xc(%esp)
 93d:	be 01 00 00 00       	mov    $0x1,%esi
 942:	8d 4c 24 03          	lea    0x3(%esp),%ecx
 946:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 94a:	eb 25                	jmp    0x971
 94c:	90                   	nop
 94d:	90                   	nop
 94e:	90                   	nop
 94f:	90                   	nop
 950:	90                   	nop
 951:	90                   	nop
 952:	90                   	nop
 953:	90                   	nop
 954:	90                   	nop
 955:	90                   	nop
 956:	90                   	nop
 957:	ba 01 00 00 00       	mov    $0x1,%edx
 95c:	b8 04 00 00 00       	mov    $0x4,%eax
 961:	cd 81                	int    $0x81
 963:	8b 44 24 04          	mov    0x4(%esp),%eax
 967:	ff 00                	incl   (%eax)
 969:	85 f6                	test   %esi,%esi
 96b:	0f 84 c8 fb ff ff    	je     0x539
 971:	0f b6 44 34 0b       	movzbl 0xb(%esp,%esi,1),%eax
 976:	4e                   	dec    %esi
 977:	88 44 24 03          	mov    %al,0x3(%esp)
 97b:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 97e:	85 db                	test   %ebx,%ebx
 980:	79 d5                	jns    0x957
 982:	8b 7d 08             	mov    0x8(%ebp),%edi
 985:	3b 7d 04             	cmp    0x4(%ebp),%edi
 988:	7d df                	jge    0x969
 98a:	8b 55 00             	mov    0x0(%ebp),%edx
 98d:	88 04 3a             	mov    %al,(%edx,%edi,1)
 990:	eb d1                	jmp    0x963
 992:	8b 78 08             	mov    0x8(%eax),%edi
 995:	3b 78 04             	cmp    0x4(%eax),%edi
 998:	7d 0f                	jge    0x9a9
 99a:	8b 00                	mov    (%eax),%eax
 99c:	c6 04 38 2d          	movb   $0x2d,(%eax,%edi,1)
 9a0:	8b 44 24 04          	mov    0x4(%esp),%eax
 9a4:	8b 38                	mov    (%eax),%edi
 9a6:	47                   	inc    %edi
 9a7:	89 38                	mov    %edi,(%eax)
 9a9:	f7 dd                	neg    %ebp
 9ab:	31 f6                	xor    %esi,%esi
 9ad:	90                   	nop
 9ae:	90                   	nop
 9af:	90                   	nop
 9b0:	90                   	nop
 9b1:	90                   	nop
 9b2:	90                   	nop
 9b3:	90                   	nop
 9b4:	90                   	nop
 9b5:	90                   	nop
 9b6:	90                   	nop
 9b7:	89 e8                	mov    %ebp,%eax
 9b9:	ba cd cc cc cc       	mov    $0xcccccccd,%edx
 9be:	f7 e2                	mul    %edx
 9c0:	c1 ea 03             	shr    $0x3,%edx
 9c3:	8d 04 12             	lea    (%edx,%edx,1),%eax
 9c6:	8d 04 80             	lea    (%eax,%eax,4),%eax
 9c9:	89 eb                	mov    %ebp,%ebx
 9cb:	29 c3                	sub    %eax,%ebx
 9cd:	80 cb 30             	or     $0x30,%bl
 9d0:	88 5c 34 0c          	mov    %bl,0xc(%esp,%esi,1)
 9d4:	46                   	inc    %esi
 9d5:	83 fd 09             	cmp    $0x9,%ebp
 9d8:	89 d5                	mov    %edx,%ebp
 9da:	77 db                	ja     0x9b7
 9dc:	8d 4c 24 03          	lea    0x3(%esp),%ecx
 9e0:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 9e4:	eb 1e                	jmp    0xa04
 9e6:	90                   	nop
 9e7:	ba 01 00 00 00       	mov    $0x1,%edx
 9ec:	b8 04 00 00 00       	mov    $0x4,%eax
 9f1:	cd 81                	int    $0x81
 9f3:	8b 44 24 04          	mov    0x4(%esp),%eax
 9f7:	8b 38                	mov    (%eax),%edi
 9f9:	47                   	inc    %edi
 9fa:	89 38                	mov    %edi,(%eax)
 9fc:	85 f6                	test   %esi,%esi
 9fe:	0f 84 35 fb ff ff    	je     0x539
 a04:	0f b6 44 34 0b       	movzbl 0xb(%esp,%esi,1),%eax
 a09:	4e                   	dec    %esi
 a0a:	88 44 24 03          	mov    %al,0x3(%esp)
 a0e:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 a11:	85 db                	test   %ebx,%ebx
 a13:	79 d2                	jns    0x9e7
 a15:	3b 7d 04             	cmp    0x4(%ebp),%edi
 a18:	7d e2                	jge    0x9fc
 a1a:	8b 55 00             	mov    0x0(%ebp),%edx
 a1d:	88 04 3a             	mov    %al,(%edx,%edi,1)
 a20:	eb d1                	jmp    0x9f3
 a22:	8b 44 24 04          	mov    0x4(%esp),%eax
 a26:	8b 00                	mov    (%eax),%eax
 a28:	83 c4 20             	add    $0x20,%esp
 a2b:	5e                   	pop    %esi
 a2c:	5f                   	pop    %edi
 a2d:	5b                   	pop    %ebx
 a2e:	5d                   	pop    %ebp
 a2f:	c3                   	ret    
 a30:	90                   	nop
 a31:	90                   	nop
 a32:	90                   	nop
 a33:	90                   	nop
 a34:	90                   	nop
 a35:	90                   	nop
 a36:	90                   	nop
 a37:	83 ec 14             	sub    $0x14,%esp
 a3a:	8b 54 24 18          	mov    0x18(%esp),%edx
 a3e:	c7 04 24 00 00 00 00 	movl   $0x0,(%esp)
 a45:	c7 44 24 04 00 00 00 	movl   $0x0,0x4(%esp)
 a4c:	00 
 a4d:	c7 44 24 08 00 00 00 	movl   $0x0,0x8(%esp)
 a54:	00 
 a55:	c7 44 24 0c 01 00 00 	movl   $0x1,0xc(%esp)
 a5c:	00 
 a5d:	8d 44 24 1c          	lea    0x1c(%esp),%eax
 a61:	89 44 24 10          	mov    %eax,0x10(%esp)
 a65:	89 e1                	mov    %esp,%ecx
 a67:	50                   	push   %eax
 a68:	e8 aa fa ff ff       	call   0x517
 a6d:	83 c4 18             	add    $0x18,%esp
 a70:	c3                   	ret    
 a71:	90                   	nop
 a72:	90                   	nop
 a73:	90                   	nop
 a74:	90                   	nop
 a75:	90                   	nop
 a76:	90                   	nop
 a77:	b8 ff ff ff ff       	mov    $0xffffffff,%eax
 a7c:	8b 4c 24 04          	mov    0x4(%esp),%ecx
 a80:	90                   	nop
 a81:	90                   	nop
 a82:	90                   	nop
 a83:	90                   	nop
 a84:	90                   	nop
 a85:	90                   	nop
 a86:	90                   	nop
 a87:	80 7c 01 01 00       	cmpb   $0x0,0x1(%ecx,%eax,1)
 a8c:	8d 40 01             	lea    0x1(%eax),%eax
 a8f:	75 f6                	jne    0xa87
 a91:	c3                   	ret    
 a92:	90                   	nop
 a93:	90                   	nop
 a94:	90                   	nop
 a95:	90                   	nop
 a96:	90                   	nop
 a97:	53                   	push   %ebx
 a98:	31 c9                	xor    %ecx,%ecx
 a9a:	8b 54 24 0c          	mov    0xc(%esp),%edx
 a9e:	8b 44 24 08          	mov    0x8(%esp),%eax
 aa2:	90                   	nop
 aa3:	90                   	nop
 aa4:	90                   	nop
 aa5:	90                   	nop
 aa6:	90                   	nop
 aa7:	0f b6 1c 0a          	movzbl (%edx,%ecx,1),%ebx
 aab:	88 1c 08             	mov    %bl,(%eax,%ecx,1)
 aae:	41                   	inc    %ecx
 aaf:	84 db                	test   %bl,%bl
 ab1:	75 f4                	jne    0xaa7
 ab3:	5b                   	pop    %ebx
 ab4:	c3                   	ret    
 ab5:	90                   	nop
 ab6:	90                   	nop
 ab7:	53                   	push   %ebx
 ab8:	57                   	push   %edi
 ab9:	56                   	push   %esi
 aba:	8b 4c 24 18          	mov    0x18(%esp),%ecx
 abe:	8b 44 24 10          	mov    0x10(%esp),%eax
 ac2:	85 c9                	test   %ecx,%ecx
 ac4:	7e 23                	jle    0xae9
 ac6:	8b 74 24 14          	mov    0x14(%esp),%esi
 aca:	31 d2                	xor    %edx,%edx
 acc:	90                   	nop
 acd:	90                   	nop
 ace:	90                   	nop
 acf:	90                   	nop
 ad0:	90                   	nop
 ad1:	90                   	nop
 ad2:	90                   	nop
 ad3:	90                   	nop
 ad4:	90                   	nop
 ad5:	90                   	nop
 ad6:	90                   	nop
 ad7:	0f b6 1c 16          	movzbl (%esi,%edx,1),%ebx
 adb:	84 db                	test   %bl,%bl
 add:	74 0c                	je     0xaeb
 adf:	88 1c 10             	mov    %bl,(%eax,%edx,1)
 ae2:	42                   	inc    %edx
 ae3:	39 d1                	cmp    %edx,%ecx
 ae5:	75 f0                	jne    0xad7
 ae7:	eb 54                	jmp    0xb3d
 ae9:	31 d2                	xor    %edx,%edx
 aeb:	39 ca                	cmp    %ecx,%edx
 aed:	7d 4e                	jge    0xb3d
 aef:	89 cf                	mov    %ecx,%edi
 af1:	29 d7                	sub    %edx,%edi
 af3:	89 d6                	mov    %edx,%esi
 af5:	f7 d6                	not    %esi
 af7:	01 ce                	add    %ecx,%esi
 af9:	83 e7 07             	and    $0x7,%edi
 afc:	74 11                	je     0xb0f
 afe:	90                   	nop
 aff:	90                   	nop
 b00:	90                   	nop
 b01:	90                   	nop
 b02:	90                   	nop
 b03:	90                   	nop
 b04:	90                   	nop
 b05:	90                   	nop
 b06:	90                   	nop
 b07:	c6 04 10 00          	movb   $0x0,(%eax,%edx,1)
 b0b:	42                   	inc    %edx
 b0c:	4f                   	dec    %edi
 b0d:	75 f8                	jne    0xb07
 b0f:	83 fe 07             	cmp    $0x7,%esi
 b12:	72 29                	jb     0xb3d
 b14:	29 d1                	sub    %edx,%ecx
 b16:	8d 54 02 07          	lea    0x7(%edx,%eax,1),%edx
 b1a:	90                   	nop
 b1b:	90                   	nop
 b1c:	90                   	nop
 b1d:	90                   	nop
 b1e:	90                   	nop
 b1f:	90                   	nop
 b20:	90                   	nop
 b21:	90                   	nop
 b22:	90                   	nop
 b23:	90                   	nop
 b24:	90                   	nop
 b25:	90                   	nop
 b26:	90                   	nop
 b27:	c7 42 f9 00 00 00 00 	movl   $0x0,-0x7(%edx)
 b2e:	c7 42 fd 00 00 00 00 	movl   $0x0,-0x3(%edx)
 b35:	83 c2 08             	add    $0x8,%edx
 b38:	83 c1 f8             	add    $0xfffffff8,%ecx
 b3b:	75 ea                	jne    0xb27
 b3d:	5e                   	pop    %esi
 b3e:	5f                   	pop    %edi
 b3f:	5b                   	pop    %ebx
 b40:	c3                   	ret    
 b41:	90                   	nop
 b42:	90                   	nop
 b43:	90                   	nop
 b44:	90                   	nop
 b45:	90                   	nop
 b46:	90                   	nop
 b47:	8b 4c 24 08          	mov    0x8(%esp),%ecx
 b4b:	8b 54 24 04          	mov    0x4(%esp),%edx
 b4f:	0f b6 02             	movzbl (%edx),%eax
 b52:	84 c0                	test   %al,%al
 b54:	74 0e                	je     0xb64
 b56:	42                   	inc    %edx
 b57:	3a 01                	cmp    (%ecx),%al
 b59:	75 0b                	jne    0xb66
 b5b:	41                   	inc    %ecx
 b5c:	0f b6 02             	movzbl (%edx),%eax
 b5f:	42                   	inc    %edx
 b60:	84 c0                	test   %al,%al
 b62:	75 f3                	jne    0xb57
 b64:	31 c0                	xor    %eax,%eax
 b66:	0f b6 c0             	movzbl %al,%eax
 b69:	0f b6 09             	movzbl (%ecx),%ecx
 b6c:	29 c8                	sub    %ecx,%eax
 b6e:	c3                   	ret    
 b6f:	90                   	nop
 b70:	90                   	nop
 b71:	90                   	nop
 b72:	90                   	nop
 b73:	90                   	nop
 b74:	90                   	nop
 b75:	90                   	nop
 b76:	90                   	nop
 b77:	53                   	push   %ebx
 b78:	57                   	push   %edi
 b79:	56                   	push   %esi
 b7a:	8b 4c 24 18          	mov    0x18(%esp),%ecx
 b7e:	85 c9                	test   %ecx,%ecx
 b80:	7e 30                	jle    0xbb2
 b82:	8b 54 24 14          	mov    0x14(%esp),%edx
 b86:	8b 74 24 10          	mov    0x10(%esp),%esi
 b8a:	49                   	dec    %ecx
 b8b:	31 ff                	xor    %edi,%edi
 b8d:	90                   	nop
 b8e:	90                   	nop
 b8f:	90                   	nop
 b90:	90                   	nop
 b91:	90                   	nop
 b92:	90                   	nop
 b93:	90                   	nop
 b94:	90                   	nop
 b95:	90                   	nop
 b96:	90                   	nop
 b97:	0f b6 1c 3e          	movzbl (%esi,%edi,1),%ebx
 b9b:	0f b6 04 3a          	movzbl (%edx,%edi,1),%eax
 b9f:	38 c3                	cmp    %al,%bl
 ba1:	75 13                	jne    0xbb6
 ba3:	31 c0                	xor    %eax,%eax
 ba5:	85 db                	test   %ebx,%ebx
 ba7:	74 11                	je     0xbba
 ba9:	39 f9                	cmp    %edi,%ecx
 bab:	8d 7f 01             	lea    0x1(%edi),%edi
 bae:	75 e7                	jne    0xb97
 bb0:	eb 08                	jmp    0xbba
 bb2:	31 c0                	xor    %eax,%eax
 bb4:	eb 04                	jmp    0xbba
 bb6:	29 c3                	sub    %eax,%ebx
 bb8:	89 d8                	mov    %ebx,%eax
 bba:	5e                   	pop    %esi
 bbb:	5f                   	pop    %edi
 bbc:	5b                   	pop    %ebx
 bbd:	c3                   	ret    
 bbe:	90                   	nop
 bbf:	90                   	nop
 bc0:	90                   	nop
 bc1:	90                   	nop
 bc2:	90                   	nop
 bc3:	90                   	nop
 bc4:	90                   	nop
 bc5:	90                   	nop
 bc6:	90                   	nop
 bc7:	53                   	push   %ebx
 bc8:	56                   	push   %esi
 bc9:	8b 4c 24 10          	mov    0x10(%esp),%ecx
 bcd:	8b 44 24 0c          	mov    0xc(%esp),%eax
 bd1:	89 c2                	mov    %eax,%edx
 bd3:	90                   	nop
 bd4:	90                   	nop
 bd5:	90                   	nop
 bd6:	90                   	nop
 bd7:	80 3a 00             	cmpb   $0x0,(%edx)
 bda:	8d 52 01             	lea    0x1(%edx),%edx
 bdd:	75 f8                	jne    0xbd7
 bdf:	31 f6                	xor    %esi,%esi
 be1:	90                   	nop
 be2:	90                   	nop
 be3:	90                   	nop
 be4:	90                   	nop
 be5:	90                   	nop
 be6:	90                   	nop
 be7:	0f b6 1c 31          	movzbl (%ecx,%esi,1),%ebx
 beb:	88 5c 32 ff          	mov    %bl,-0x1(%edx,%esi,1)
 bef:	46                   	inc    %esi
 bf0:	84 db                	test   %bl,%bl
 bf2:	75 f3                	jne    0xbe7
 bf4:	5e                   	pop    %esi
 bf5:	5b                   	pop    %ebx
 bf6:	c3                   	ret    
 bf7:	53                   	push   %ebx
 bf8:	57                   	push   %edi
 bf9:	56                   	push   %esi
 bfa:	8b 74 24 18          	mov    0x18(%esp),%esi
 bfe:	8b 44 24 10          	mov    0x10(%esp),%eax
 c02:	85 f6                	test   %esi,%esi
 c04:	7e 6d                	jle    0xc73
 c06:	8b 4c 24 14          	mov    0x14(%esp),%ecx
 c0a:	89 f2                	mov    %esi,%edx
 c0c:	83 e2 03             	and    $0x3,%edx
 c0f:	31 ff                	xor    %edi,%edi
 c11:	83 fe 04             	cmp    $0x4,%esi
 c14:	72 3a                	jb     0xc50
 c16:	83 e6 fc             	and    $0xfffffffc,%esi
 c19:	31 ff                	xor    %edi,%edi
 c1b:	90                   	nop
 c1c:	90                   	nop
 c1d:	90                   	nop
 c1e:	90                   	nop
 c1f:	90                   	nop
 c20:	90                   	nop
 c21:	90                   	nop
 c22:	90                   	nop
 c23:	90                   	nop
 c24:	90                   	nop
 c25:	90                   	nop
 c26:	90                   	nop
 c27:	0f b6 1c 39          	movzbl (%ecx,%edi,1),%ebx
 c2b:	88 1c 38             	mov    %bl,(%eax,%edi,1)
 c2e:	0f b6 5c 39 01       	movzbl 0x1(%ecx,%edi,1),%ebx
 c33:	88 5c 38 01          	mov    %bl,0x1(%eax,%edi,1)
 c37:	0f b6 5c 39 02       	movzbl 0x2(%ecx,%edi,1),%ebx
 c3c:	88 5c 38 02          	mov    %bl,0x2(%eax,%edi,1)
 c40:	0f b6 5c 39 03       	movzbl 0x3(%ecx,%edi,1),%ebx
 c45:	88 5c 38 03          	mov    %bl,0x3(%eax,%edi,1)
 c49:	83 c7 04             	add    $0x4,%edi
 c4c:	39 fe                	cmp    %edi,%esi
 c4e:	75 d7                	jne    0xc27
 c50:	85 d2                	test   %edx,%edx
 c52:	74 1f                	je     0xc73
 c54:	8d 34 38             	lea    (%eax,%edi,1),%esi
 c57:	01 f9                	add    %edi,%ecx
 c59:	31 ff                	xor    %edi,%edi
 c5b:	90                   	nop
 c5c:	90                   	nop
 c5d:	90                   	nop
 c5e:	90                   	nop
 c5f:	90                   	nop
 c60:	90                   	nop
 c61:	90                   	nop
 c62:	90                   	nop
 c63:	90                   	nop
 c64:	90                   	nop
 c65:	90                   	nop
 c66:	90                   	nop
 c67:	0f b6 1c 39          	movzbl (%ecx,%edi,1),%ebx
 c6b:	88 1c 3e             	mov    %bl,(%esi,%edi,1)
 c6e:	47                   	inc    %edi
 c6f:	39 fa                	cmp    %edi,%edx
 c71:	75 f4                	jne    0xc67
 c73:	5e                   	pop    %esi
 c74:	5f                   	pop    %edi
 c75:	5b                   	pop    %ebx
 c76:	c3                   	ret    
 c77:	57                   	push   %edi
 c78:	56                   	push   %esi
 c79:	8b 7c 24 14          	mov    0x14(%esp),%edi
 c7d:	8b 44 24 0c          	mov    0xc(%esp),%eax
 c81:	85 ff                	test   %edi,%edi
 c83:	7e 58                	jle    0xcdd
 c85:	8b 4c 24 10          	mov    0x10(%esp),%ecx
 c89:	89 fa                	mov    %edi,%edx
 c8b:	83 e2 07             	and    $0x7,%edx
 c8e:	31 f6                	xor    %esi,%esi
 c90:	83 ff 08             	cmp    $0x8,%edi
 c93:	72 38                	jb     0xccd
 c95:	83 e7 f8             	and    $0xfffffff8,%edi
 c98:	31 f6                	xor    %esi,%esi
 c9a:	90                   	nop
 c9b:	90                   	nop
 c9c:	90                   	nop
 c9d:	90                   	nop
 c9e:	90                   	nop
 c9f:	90                   	nop
 ca0:	90                   	nop
 ca1:	90                   	nop
 ca2:	90                   	nop
 ca3:	90                   	nop
 ca4:	90                   	nop
 ca5:	90                   	nop
 ca6:	90                   	nop
 ca7:	88 0c 30             	mov    %cl,(%eax,%esi,1)
 caa:	88 4c 30 01          	mov    %cl,0x1(%eax,%esi,1)
 cae:	88 4c 30 02          	mov    %cl,0x2(%eax,%esi,1)
 cb2:	88 4c 30 03          	mov    %cl,0x3(%eax,%esi,1)
 cb6:	88 4c 30 04          	mov    %cl,0x4(%eax,%esi,1)
 cba:	88 4c 30 05          	mov    %cl,0x5(%eax,%esi,1)
 cbe:	88 4c 30 06          	mov    %cl,0x6(%eax,%esi,1)
 cc2:	88 4c 30 07          	mov    %cl,0x7(%eax,%esi,1)
 cc6:	83 c6 08             	add    $0x8,%esi
 cc9:	39 f7                	cmp    %esi,%edi
 ccb:	75 da                	jne    0xca7
 ccd:	85 d2                	test   %edx,%edx
 ccf:	74 0c                	je     0xcdd
 cd1:	01 c6                	add    %eax,%esi
 cd3:	90                   	nop
 cd4:	90                   	nop
 cd5:	90                   	nop
 cd6:	90                   	nop
 cd7:	88 0e                	mov    %cl,(%esi)
 cd9:	46                   	inc    %esi
 cda:	4a                   	dec    %edx
 cdb:	75 fa                	jne    0xcd7
 cdd:	5e                   	pop    %esi
 cde:	5f                   	pop    %edi
 cdf:	c3                   	ret    
 ce0:	90                   	nop
 ce1:	90                   	nop
 ce2:	90                   	nop
 ce3:	90                   	nop
 ce4:	90                   	nop
 ce5:	90                   	nop
 ce6:	90                   	nop
 ce7:	55                   	push   %ebp
 ce8:	53                   	push   %ebx
 ce9:	57                   	push   %edi
 cea:	56                   	push   %esi
 ceb:	83 ec 0c             	sub    $0xc,%esp
 cee:	31 d2                	xor    %edx,%edx
 cf0:	8b 44 24 20          	mov    0x20(%esp),%eax
 cf4:	90                   	nop
 cf5:	90                   	nop
 cf6:	90                   	nop
 cf7:	80 3c 10 00          	cmpb   $0x0,(%eax,%edx,1)
 cfb:	8d 52 01             	lea    0x1(%edx),%edx
 cfe:	75 f7                	jne    0xcf7
 d00:	8d 7a ff             	lea    -0x1(%edx),%edi
 d03:	80 3d b0 0c 16 00 00 	cmpb   $0x0,0x160cb0
 d0a:	75 1b                	jne    0xd27
 d0c:	c7 05 c0 0c 16 00 f8 	movl   $0xfff8,0x160cc0
 d13:	ff 00 00 
 d16:	c7 05 c4 0c 16 00 00 	movl   $0x0,0x160cc4
 d1d:	00 00 00 
 d20:	c6 05 b0 0c 16 00 01 	movb   $0x1,0x160cb0
 d27:	89 fe                	mov    %edi,%esi
 d29:	81 e6 f8 ff ff 7f    	and    $0x7ffffff8,%esi
 d2f:	8d ae d0 0c 16 00    	lea    0x160cd0(%esi),%ebp
 d35:	31 c0                	xor    %eax,%eax
 d37:	81 fd c0 0c 17 00    	cmp    $0x170cc0,%ebp
 d3d:	0f 87 ef 00 00 00    	ja     0xe32
 d43:	8d 5e 08             	lea    0x8(%esi),%ebx
 d46:	83 3d c4 0c 16 00 00 	cmpl   $0x0,0x160cc4
 d4d:	8b 0d c0 0c 16 00    	mov    0x160cc0,%ecx
 d53:	89 1c 24             	mov    %ebx,(%esp)
 d56:	89 74 24 04          	mov    %esi,0x4(%esp)
 d5a:	75 10                	jne    0xd6c
 d5c:	39 d9                	cmp    %ebx,%ecx
 d5e:	72 0c                	jb     0xd6c
 d60:	bb c0 0c 16 00       	mov    $0x160cc0,%ebx
 d65:	b8 c8 0c 16 00       	mov    $0x160cc8,%eax
 d6a:	eb 41                	jmp    0xdad
 d6c:	89 7c 24 08          	mov    %edi,0x8(%esp)
 d70:	bb c0 0c 16 00       	mov    $0x160cc0,%ebx
 d75:	90                   	nop
 d76:	90                   	nop
 d77:	89 df                	mov    %ebx,%edi
 d79:	01 cb                	add    %ecx,%ebx
 d7b:	8b 2c 24             	mov    (%esp),%ebp
 d7e:	8d 6c 1d 10          	lea    0x10(%ebp,%ebx,1),%ebp
 d82:	81 fd c0 0c 17 00    	cmp    $0x170cc0,%ebp
 d88:	0f 87 a4 00 00 00    	ja     0xe32
 d8e:	89 ce                	mov    %ecx,%esi
 d90:	8d 5c 39 08          	lea    0x8(%ecx,%edi,1),%ebx
 d94:	83 7b 04 00          	cmpl   $0x0,0x4(%ebx)
 d98:	8b 0b                	mov    (%ebx),%ecx
 d9a:	75 db                	jne    0xd77
 d9c:	3b 0c 24             	cmp    (%esp),%ecx
 d9f:	72 d6                	jb     0xd77
 da1:	8d 44 3e 10          	lea    0x10(%esi,%edi,1),%eax
 da5:	8b 7c 24 08          	mov    0x8(%esp),%edi
 da9:	8b 74 24 04          	mov    0x4(%esp),%esi
 dad:	83 c6 18             	add    $0x18,%esi
 db0:	39 f1                	cmp    %esi,%ecx
 db2:	72 16                	jb     0xdca
 db4:	2b 4c 24 04          	sub    0x4(%esp),%ecx
 db8:	83 c1 f0             	add    $0xfffffff0,%ecx
 dbb:	89 4d 00             	mov    %ecx,0x0(%ebp)
 dbe:	c7 45 04 00 00 00 00 	movl   $0x0,0x4(%ebp)
 dc5:	8b 34 24             	mov    (%esp),%esi
 dc8:	89 33                	mov    %esi,(%ebx)
 dca:	c7 43 04 01 00 00 00 	movl   $0x1,0x4(%ebx)
 dd1:	31 f6                	xor    %esi,%esi
 dd3:	83 ff 03             	cmp    $0x3,%edi
 dd6:	8b 4c 24 20          	mov    0x20(%esp),%ecx
 dda:	72 36                	jb     0xe12
 ddc:	89 d6                	mov    %edx,%esi
 dde:	83 e6 fc             	and    $0xfffffffc,%esi
 de1:	89 f7                	mov    %esi,%edi
 de3:	31 f6                	xor    %esi,%esi
 de5:	90                   	nop
 de6:	90                   	nop
 de7:	0f b6 1c 31          	movzbl (%ecx,%esi,1),%ebx
 deb:	88 1c 30             	mov    %bl,(%eax,%esi,1)
 dee:	0f b6 5c 31 01       	movzbl 0x1(%ecx,%esi,1),%ebx
 df3:	88 5c 30 01          	mov    %bl,0x1(%eax,%esi,1)
 df7:	0f b6 5c 31 02       	movzbl 0x2(%ecx,%esi,1),%ebx
 dfc:	88 5c 30 02          	mov    %bl,0x2(%eax,%esi,1)
 e00:	0f b6 5c 31 03       	movzbl 0x3(%ecx,%esi,1),%ebx
 e05:	88 5c 30 03          	mov    %bl,0x3(%eax,%esi,1)
 e09:	83 c6 04             	add    $0x4,%esi
 e0c:	89 fb                	mov    %edi,%ebx
 e0e:	39 f7                	cmp    %esi,%edi
 e10:	75 d5                	jne    0xde7
 e12:	f6 c2 03             	test   $0x3,%dl
 e15:	74 1b                	je     0xe32
 e17:	83 e2 03             	and    $0x3,%edx
 e1a:	90                   	nop
 e1b:	90                   	nop
 e1c:	90                   	nop
 e1d:	90                   	nop
 e1e:	90                   	nop
 e1f:	90                   	nop
 e20:	90                   	nop
 e21:	90                   	nop
 e22:	90                   	nop
 e23:	90                   	nop
 e24:	90                   	nop
 e25:	90                   	nop
 e26:	90                   	nop
 e27:	0f b6 1c 31          	movzbl (%ecx,%esi,1),%ebx
 e2b:	88 1c 30             	mov    %bl,(%eax,%esi,1)
 e2e:	46                   	inc    %esi
 e2f:	4a                   	dec    %edx
 e30:	75 f5                	jne    0xe27
 e32:	83 c4 0c             	add    $0xc,%esp
 e35:	5e                   	pop    %esi
 e36:	5f                   	pop    %edi
 e37:	5b                   	pop    %ebx
 e38:	5d                   	pop    %ebp
 e39:	c3                   	ret    
 e3a:	90                   	nop
 e3b:	90                   	nop
 e3c:	90                   	nop
 e3d:	90                   	nop
 e3e:	90                   	nop
 e3f:	90                   	nop
 e40:	90                   	nop
 e41:	90                   	nop
 e42:	90                   	nop
 e43:	90                   	nop
 e44:	90                   	nop
 e45:	90                   	nop
 e46:	90                   	nop
 e47:	8b 44 24 04          	mov    0x4(%esp),%eax
 e4b:	0f be 4c 24 08       	movsbl 0x8(%esp),%ecx
 e50:	0f be 10             	movsbl (%eax),%edx
 e53:	39 d1                	cmp    %edx,%ecx
 e55:	74 0d                	je     0xe64
 e57:	84 d2                	test   %dl,%dl
 e59:	74 0a                	je     0xe65
 e5b:	0f be 50 01          	movsbl 0x1(%eax),%edx
 e5f:	40                   	inc    %eax
 e60:	39 d1                	cmp    %edx,%ecx
 e62:	75 f3                	jne    0xe57
 e64:	c3                   	ret    
 e65:	31 c0                	xor    %eax,%eax
 e67:	c3                   	ret    
 e68:	90                   	nop
 e69:	90                   	nop
 e6a:	90                   	nop
 e6b:	90                   	nop
 e6c:	90                   	nop
 e6d:	90                   	nop
 e6e:	90                   	nop
 e6f:	90                   	nop
 e70:	90                   	nop
 e71:	90                   	nop
 e72:	90                   	nop
 e73:	90                   	nop
 e74:	90                   	nop
 e75:	90                   	nop
 e76:	90                   	nop
 e77:	53                   	push   %ebx
 e78:	56                   	push   %esi
 e79:	ba ff ff ff ff       	mov    $0xffffffff,%edx
 e7e:	8b 4c 24 10          	mov    0x10(%esp),%ecx
 e82:	8b 44 24 0c          	mov    0xc(%esp),%eax
 e86:	90                   	nop
 e87:	80 7c 11 01 00       	cmpb   $0x0,0x1(%ecx,%edx,1)
 e8c:	8d 52 01             	lea    0x1(%edx),%edx
 e8f:	75 f6                	jne    0xe87
 e91:	85 d2                	test   %edx,%edx
 e93:	74 3d                	je     0xed2
 e95:	80 38 00             	cmpb   $0x0,(%eax)
 e98:	74 36                	je     0xed0
 e9a:	be 01 00 00 00       	mov    $0x1,%esi
 e9f:	90                   	nop
 ea0:	90                   	nop
 ea1:	90                   	nop
 ea2:	90                   	nop
 ea3:	90                   	nop
 ea4:	90                   	nop
 ea5:	90                   	nop
 ea6:	90                   	nop
 ea7:	0f b6 5c 30 ff       	movzbl -0x1(%eax,%esi,1),%ebx
 eac:	3a 5c 31 ff          	cmp    -0x1(%ecx,%esi,1),%bl
 eb0:	75 15                	jne    0xec7
 eb2:	84 db                	test   %bl,%bl
 eb4:	74 1c                	je     0xed2
 eb6:	39 f2                	cmp    %esi,%edx
 eb8:	8d 76 01             	lea    0x1(%esi),%esi
 ebb:	75 ea                	jne    0xea7
 ebd:	eb 13                	jmp    0xed2
 ebf:	90                   	nop
 ec0:	90                   	nop
 ec1:	90                   	nop
 ec2:	90                   	nop
 ec3:	90                   	nop
 ec4:	90                   	nop
 ec5:	90                   	nop
 ec6:	90                   	nop
 ec7:	80 78 01 00          	cmpb   $0x0,0x1(%eax)
 ecb:	8d 40 01             	lea    0x1(%eax),%eax
 ece:	75 ca                	jne    0xe9a
 ed0:	31 c0                	xor    %eax,%eax
 ed2:	5e                   	pop    %esi
 ed3:	5b                   	pop    %ebx
 ed4:	c3                   	ret    
 ed5:	00 00                	add    %al,(%eax)
 ed7:	0c 03                	or     $0x3,%al
 ed9:	16                   	push   %ss
 eda:	00 b0 03 16 00 7f    	add    %dh,0x7f001603(%eax)
 ee0:	03 16                	add    (%esi),%edx
 ee2:	00 7f 03             	add    %bh,0x3(%edi)
 ee5:	16                   	push   %ss
 ee6:	00 7f 03             	add    %bh,0x3(%edi)
 ee9:	16                   	push   %ss
 eea:	00 7f 03             	add    %bh,0x3(%edi)
 eed:	16                   	push   %ss
 eee:	00 7f 03             	add    %bh,0x3(%edi)
 ef1:	16                   	push   %ss
 ef2:	00 7f 03             	add    %bh,0x3(%edi)
 ef5:	16                   	push   %ss
 ef6:	00 7f 03             	add    %bh,0x3(%edi)
 ef9:	16                   	push   %ss
 efa:	00 7f 03             	add    %bh,0x3(%edi)
 efd:	16                   	push   %ss
 efe:	00 7f 03             	add    %bh,0x3(%edi)
 f01:	16                   	push   %ss
 f02:	00 7f 03             	add    %bh,0x3(%edi)
 f05:	16                   	push   %ss
 f06:	00 7f 03             	add    %bh,0x3(%edi)
 f09:	16                   	push   %ss
 f0a:	00 7f 03             	add    %bh,0x3(%edi)
 f0d:	16                   	push   %ss
 f0e:	00 7f 03             	add    %bh,0x3(%edi)
 f11:	16                   	push   %ss
 f12:	00 7f 03             	add    %bh,0x3(%edi)
 f15:	16                   	push   %ss
 f16:	00 f5                	add    %dh,%ch
 f18:	03 16                	add    (%esi),%edx
 f1a:	00 7f 03             	add    %bh,0x3(%edi)
 f1d:	16                   	push   %ss
 f1e:	00 4c 04 16          	add    %cl,0x16(%esp,%eax,1)
 f22:	00 7f 03             	add    %bh,0x3(%edi)
 f25:	16                   	push   %ss
 f26:	00 7f 03             	add    %bh,0x3(%edi)
 f29:	16                   	push   %ss
 f2a:	00 95 04 16 00 28    	add    %dl,0x28001604(%ebp)
 f30:	6e                   	outsb  %ds:(%esi),(%dx)
 f31:	75 6c                	jne    0xf9f
 f33:	6c                   	insb   (%dx),%es:(%edi)
 f34:	29 00                	sub    %eax,(%eax)
