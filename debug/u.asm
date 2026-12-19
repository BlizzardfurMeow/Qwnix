
debug\u.elf:     file format binary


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
  18:	41                   	inc    %ecx
  19:	02 10                	add    (%eax),%dl
  1b:	00 34 00             	add    %dh,(%eax,%eax,1)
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
  44:	76 02                	jbe    0x48
  46:	00 00                	add    %al,(%eax)
  48:	76 02                	jbe    0x4c
  4a:	00 00                	add    %al,(%eax)
  4c:	07                   	pop    %es
  4d:	00 00                	add    %al,(%eax)
  4f:	00 00                	add    %al,(%eax)
  51:	10 00                	adc    %al,(%eax)
  53:	00 01                	add    %al,(%ecx)
  55:	00 00                	add    %al,(%eax)
  57:	00 76 02             	add    %dh,0x2(%esi)
  5a:	00 00                	add    %al,(%eax)
  5c:	00 00                	add    %al,(%eax)
  5e:	16                   	push   %ss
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
  85:	3c 00                	cmp    $0x0,%al
  87:	00 00                	add    %al,(%eax)
  89:	8d 45 c8             	lea    -0x38(%ebp),%eax
  8c:	50                   	push   %eax
  8d:	b8 00 00 00 00       	mov    $0x0,%eax
  92:	59                   	pop    %ecx
  93:	89 01                	mov    %eax,(%ecx)
  95:	8d 45 fc             	lea    -0x4(%ebp),%eax
  98:	50                   	push   %eax
  99:	b8 05 00 00 00       	mov    $0x5,%eax
  9e:	59                   	pop    %ecx
  9f:	89 01                	mov    %eax,(%ecx)
  a1:	8d 45 fc             	lea    -0x4(%ebp),%eax
  a4:	50                   	push   %eax
  a5:	8b 45 fc             	mov    -0x4(%ebp),%eax
  a8:	50                   	push   %eax
  a9:	b8 14 00 00 00       	mov    $0x14,%eax
  ae:	59                   	pop    %ecx
  af:	91                   	xchg   %eax,%ecx
  b0:	29 c8                	sub    %ecx,%eax
  b2:	59                   	pop    %ecx
  b3:	89 01                	mov    %eax,(%ecx)
  b5:	8b 45 fc             	mov    -0x4(%ebp),%eax
  b8:	50                   	push   %eax
  b9:	b8 00 00 00 00       	mov    $0x0,%eax
  be:	59                   	pop    %ecx
  bf:	91                   	xchg   %eax,%ecx
  c0:	39 c8                	cmp    %ecx,%eax
  c2:	0f 97 c1             	seta   %cl
  c5:	0f b6 c1             	movzbl %cl,%eax
  c8:	85 c0                	test   %eax,%eax
  ca:	0f 84 12 00 00 00    	je     0xe2
  d0:	8d 45 c8             	lea    -0x38(%ebp),%eax
  d3:	50                   	push   %eax
  d4:	8b 08                	mov    (%eax),%ecx
  d6:	51                   	push   %ecx
  d7:	b8 01 00 00 00       	mov    $0x1,%eax
  dc:	59                   	pop    %ecx
  dd:	01 c1                	add    %eax,%ecx
  df:	5a                   	pop    %edx
  e0:	89 0a                	mov    %ecx,(%edx)
  e2:	8d 45 fc             	lea    -0x4(%ebp),%eax
  e5:	50                   	push   %eax
  e6:	b8 01 00 00 00       	mov    $0x1,%eax
  eb:	f7 d8                	neg    %eax
  ed:	59                   	pop    %ecx
  ee:	89 01                	mov    %eax,(%ecx)
  f0:	8d 45 fc             	lea    -0x4(%ebp),%eax
  f3:	50                   	push   %eax
  f4:	8b 45 fc             	mov    -0x4(%ebp),%eax
  f7:	50                   	push   %eax
  f8:	b8 01 00 00 00       	mov    $0x1,%eax
  fd:	59                   	pop    %ecx
  fe:	91                   	xchg   %eax,%ecx
  ff:	d3 e8                	shr    %cl,%eax
 101:	59                   	pop    %ecx
 102:	89 01                	mov    %eax,(%ecx)
 104:	8b 45 fc             	mov    -0x4(%ebp),%eax
 107:	50                   	push   %eax
 108:	b8 ff ff ff 7f       	mov    $0x7fffffff,%eax
 10d:	59                   	pop    %ecx
 10e:	91                   	xchg   %eax,%ecx
 10f:	39 c8                	cmp    %ecx,%eax
 111:	0f 94 c1             	sete   %cl
 114:	0f b6 c1             	movzbl %cl,%eax
 117:	85 c0                	test   %eax,%eax
 119:	0f 84 12 00 00 00    	je     0x131
 11f:	8d 45 c8             	lea    -0x38(%ebp),%eax
 122:	50                   	push   %eax
 123:	8b 08                	mov    (%eax),%ecx
 125:	51                   	push   %ecx
 126:	b8 02 00 00 00       	mov    $0x2,%eax
 12b:	59                   	pop    %ecx
 12c:	01 c1                	add    %eax,%ecx
 12e:	5a                   	pop    %edx
 12f:	89 0a                	mov    %ecx,(%edx)
 131:	8d 45 f8             	lea    -0x8(%ebp),%eax
 134:	50                   	push   %eax
 135:	b8 c8 00 00 00       	mov    $0xc8,%eax
 13a:	59                   	pop    %ecx
 13b:	88 01                	mov    %al,(%ecx)
 13d:	0f b6 45 f8          	movzbl -0x8(%ebp),%eax
 141:	50                   	push   %eax
 142:	b8 c8 00 00 00       	mov    $0xc8,%eax
 147:	59                   	pop    %ecx
 148:	91                   	xchg   %eax,%ecx
 149:	39 c8                	cmp    %ecx,%eax
 14b:	0f 94 c1             	sete   %cl
 14e:	0f b6 c1             	movzbl %cl,%eax
 151:	85 c0                	test   %eax,%eax
 153:	0f 84 12 00 00 00    	je     0x16b
 159:	8d 45 c8             	lea    -0x38(%ebp),%eax
 15c:	50                   	push   %eax
 15d:	8b 08                	mov    (%eax),%ecx
 15f:	51                   	push   %ecx
 160:	b8 04 00 00 00       	mov    $0x4,%eax
 165:	59                   	pop    %ecx
 166:	01 c1                	add    %eax,%ecx
 168:	5a                   	pop    %edx
 169:	89 0a                	mov    %ecx,(%edx)
 16b:	8d 45 f4             	lea    -0xc(%ebp),%eax
 16e:	50                   	push   %eax
 16f:	b8 fa 00 00 00       	mov    $0xfa,%eax
 174:	59                   	pop    %ecx
 175:	88 01                	mov    %al,(%ecx)
 177:	8d 45 f4             	lea    -0xc(%ebp),%eax
 17a:	0f b6 00             	movzbl (%eax),%eax
 17d:	50                   	push   %eax
 17e:	b8 fa 00 00 00       	mov    $0xfa,%eax
 183:	59                   	pop    %ecx
 184:	91                   	xchg   %eax,%ecx
 185:	39 c8                	cmp    %ecx,%eax
 187:	0f 94 c1             	sete   %cl
 18a:	0f b6 c1             	movzbl %cl,%eax
 18d:	85 c0                	test   %eax,%eax
 18f:	0f 84 12 00 00 00    	je     0x1a7
 195:	8d 45 c8             	lea    -0x38(%ebp),%eax
 198:	50                   	push   %eax
 199:	8b 08                	mov    (%eax),%ecx
 19b:	51                   	push   %ecx
 19c:	b8 08 00 00 00       	mov    $0x8,%eax
 1a1:	59                   	pop    %ecx
 1a2:	01 c1                	add    %eax,%ecx
 1a4:	5a                   	pop    %edx
 1a5:	89 0a                	mov    %ecx,(%edx)
 1a7:	8d 45 cc             	lea    -0x34(%ebp),%eax
 1aa:	50                   	push   %eax
 1ab:	b8 5d 02 10 00       	mov    $0x10025d,%eax
 1b0:	50                   	push   %eax
 1b1:	8b 45 fc             	mov    -0x4(%ebp),%eax
 1b4:	50                   	push   %eax
 1b5:	8b 45 c8             	mov    -0x38(%ebp),%eax
 1b8:	50                   	push   %eax
 1b9:	8b 44 24 00          	mov    0x0(%esp),%eax
 1bd:	8b 4c 24 0c          	mov    0xc(%esp),%ecx
 1c1:	89 44 24 0c          	mov    %eax,0xc(%esp)
 1c5:	89 4c 24 00          	mov    %ecx,0x0(%esp)
 1c9:	8b 44 24 04          	mov    0x4(%esp),%eax
 1cd:	8b 4c 24 08          	mov    0x8(%esp),%ecx
 1d1:	89 44 24 08          	mov    %eax,0x8(%esp)
 1d5:	89 4c 24 04          	mov    %ecx,0x4(%esp)
 1d9:	e8 62 00 06 00       	call   0x60240
 1de:	83 c4 10             	add    $0x10,%esp
 1e1:	8d 45 c4             	lea    -0x3c(%ebp),%eax
 1e4:	50                   	push   %eax
 1e5:	b8 68 02 10 00       	mov    $0x100268,%eax
 1ea:	50                   	push   %eax
 1eb:	b8 01 00 00 00       	mov    $0x1,%eax
 1f0:	50                   	push   %eax
 1f1:	b8 00 04 00 00       	mov    $0x400,%eax
 1f6:	59                   	pop    %ecx
 1f7:	91                   	xchg   %eax,%ecx
 1f8:	09 c8                	or     %ecx,%eax
 1fa:	50                   	push   %eax
 1fb:	59                   	pop    %ecx
 1fc:	5b                   	pop    %ebx
 1fd:	b8 05 00 00 00       	mov    $0x5,%eax
 202:	cd 81                	int    $0x81
 204:	59                   	pop    %ecx
 205:	89 01                	mov    %eax,(%ecx)
 207:	8b 45 c4             	mov    -0x3c(%ebp),%eax
 20a:	50                   	push   %eax
 20b:	8d 45 cc             	lea    -0x34(%ebp),%eax
 20e:	50                   	push   %eax
 20f:	8d 45 cc             	lea    -0x34(%ebp),%eax
 212:	50                   	push   %eax
 213:	e8 d8 05 06 00       	call   0x607f0
 218:	83 c4 04             	add    $0x4,%esp
 21b:	50                   	push   %eax
 21c:	5a                   	pop    %edx
 21d:	59                   	pop    %ecx
 21e:	5b                   	pop    %ebx
 21f:	b8 04 00 00 00       	mov    $0x4,%eax
 224:	cd 81                	int    $0x81
 226:	8b 45 c4             	mov    -0x3c(%ebp),%eax
 229:	50                   	push   %eax
 22a:	5b                   	pop    %ebx
 22b:	b8 06 00 00 00       	mov    $0x6,%eax
 230:	cd 81                	int    $0x81
 232:	b8 00 00 00 00       	mov    $0x0,%eax
 237:	89 ec                	mov    %ebp,%esp
 239:	5d                   	pop    %ebp
 23a:	c3                   	ret    
 23b:	31 c0                	xor    %eax,%eax
 23d:	89 ec                	mov    %ebp,%esp
 23f:	5d                   	pop    %ebp
 240:	c3                   	ret    
 241:	8b 04 24             	mov    (%esp),%eax
 244:	8d 44 24 04          	lea    0x4(%esp),%eax
 248:	51                   	push   %ecx
 249:	50                   	push   %eax
 24a:	e8 31 fe ff ff       	call   0x80
 24f:	83 c4 08             	add    $0x8,%esp
 252:	89 c3                	mov    %eax,%ebx
 254:	b8 01 00 00 00       	mov    $0x1,%eax
 259:	cd 81                	int    $0x81
 25b:	eb fe                	jmp    0x25b
 25d:	75 3d                	jne    0x29c
 25f:	25 64 20 6e 3d       	and    $0x3d6e2064,%eax
 264:	25 64 0a 00 2f       	and    $0x2f000a64,%eax
 269:	74 6d                	je     0x2d8
 26b:	70 2f                	jo     0x29c
 26d:	63 63 5f             	arpl   %sp,0x5f(%ebx)
 270:	75 2e                	jne    0x2a0
 272:	74 78                	je     0x2ec
 274:	74 00                	je     0x276
 276:	c3                   	ret    
 277:	cc                   	int3   
 278:	cc                   	int3   
 279:	cc                   	int3   
 27a:	cc                   	int3   
 27b:	cc                   	int3   
 27c:	cc                   	int3   
 27d:	cc                   	int3   
 27e:	cc                   	int3   
 27f:	cc                   	int3   
 280:	cc                   	int3   
 281:	cc                   	int3   
 282:	cc                   	int3   
 283:	cc                   	int3   
 284:	cc                   	int3   
 285:	cc                   	int3   
 286:	55                   	push   %ebp
 287:	53                   	push   %ebx
 288:	57                   	push   %edi
 289:	56                   	push   %esi
 28a:	8b 4c 24 14          	mov    0x14(%esp),%ecx
 28e:	31 c0                	xor    %eax,%eax
 290:	85 c9                	test   %ecx,%ecx
 292:	0f 8e a3 00 00 00    	jle    0x33b
 298:	80 3d b0 0c 16 00 00 	cmpb   $0x0,0x160cb0
 29f:	75 1b                	jne    0x2bc
 2a1:	c7 05 c0 0c 16 00 f8 	movl   $0xfff8,0x160cc0
 2a8:	ff 00 00 
 2ab:	c7 05 c4 0c 16 00 00 	movl   $0x0,0x160cc4
 2b2:	00 00 00 
 2b5:	c6 05 b0 0c 16 00 01 	movb   $0x1,0x160cb0
 2bc:	83 c1 07             	add    $0x7,%ecx
 2bf:	83 e1 f8             	and    $0xfffffff8,%ecx
 2c2:	8d 91 c8 0c 16 00    	lea    0x160cc8(%ecx),%edx
 2c8:	81 fa c0 0c 17 00    	cmp    $0x170cc0,%edx
 2ce:	77 6b                	ja     0x33b
 2d0:	83 3d c4 0c 16 00 00 	cmpl   $0x0,0x160cc4
 2d7:	8b 35 c0 0c 16 00    	mov    0x160cc0,%esi
 2dd:	75 10                	jne    0x2ef
 2df:	39 ce                	cmp    %ecx,%esi
 2e1:	72 0c                	jb     0x2ef
 2e3:	bf c0 0c 16 00       	mov    $0x160cc0,%edi
 2e8:	b8 c8 0c 16 00       	mov    $0x160cc8,%eax
 2ed:	eb 2e                	jmp    0x31d
 2ef:	bf c0 0c 16 00       	mov    $0x160cc0,%edi
 2f4:	90                   	nop
 2f5:	90                   	nop
 2f6:	8d 14 3e             	lea    (%esi,%edi,1),%edx
 2f9:	8d 54 11 10          	lea    0x10(%ecx,%edx,1),%edx
 2fd:	81 fa c0 0c 17 00    	cmp    $0x170cc0,%edx
 303:	77 36                	ja     0x33b
 305:	89 fb                	mov    %edi,%ebx
 307:	89 f5                	mov    %esi,%ebp
 309:	8d 7c 3e 08          	lea    0x8(%esi,%edi,1),%edi
 30d:	83 7f 04 00          	cmpl   $0x0,0x4(%edi)
 311:	8b 37                	mov    (%edi),%esi
 313:	75 e1                	jne    0x2f6
 315:	39 ce                	cmp    %ecx,%esi
 317:	72 dd                	jb     0x2f6
 319:	8d 44 1d 10          	lea    0x10(%ebp,%ebx,1),%eax
 31d:	8d 59 10             	lea    0x10(%ecx),%ebx
 320:	39 de                	cmp    %ebx,%esi
 322:	72 10                	jb     0x334
 324:	29 ce                	sub    %ecx,%esi
 326:	83 c6 f8             	add    $0xfffffff8,%esi
 329:	89 32                	mov    %esi,(%edx)
 32b:	c7 42 04 00 00 00 00 	movl   $0x0,0x4(%edx)
 332:	89 0f                	mov    %ecx,(%edi)
 334:	c7 47 04 01 00 00 00 	movl   $0x1,0x4(%edi)
 33b:	5e                   	pop    %esi
 33c:	5f                   	pop    %edi
 33d:	5b                   	pop    %ebx
 33e:	5d                   	pop    %ebp
 33f:	c3                   	ret    
 340:	90                   	nop
 341:	90                   	nop
 342:	90                   	nop
 343:	90                   	nop
 344:	90                   	nop
 345:	90                   	nop
 346:	56                   	push   %esi
 347:	8b 44 24 08          	mov    0x8(%esp),%eax
 34b:	85 c0                	test   %eax,%eax
 34d:	74 3a                	je     0x389
 34f:	f6 05 b0 0c 16 00 01 	testb  $0x1,0x160cb0
 356:	74 31                	je     0x389
 358:	8d 48 f8             	lea    -0x8(%eax),%ecx
 35b:	81 f9 c0 0c 16 00    	cmp    $0x160cc0,%ecx
 361:	72 26                	jb     0x389
 363:	81 f9 c0 0c 17 00    	cmp    $0x170cc0,%ecx
 369:	73 1e                	jae    0x389
 36b:	c7 40 fc 00 00 00 00 	movl   $0x0,-0x4(%eax)
 372:	8b 50 f8             	mov    -0x8(%eax),%edx
 375:	8d 74 10 08          	lea    0x8(%eax,%edx,1),%esi
 379:	81 fe c0 0c 17 00    	cmp    $0x170cc0,%esi
 37f:	77 08                	ja     0x389
 381:	01 d0                	add    %edx,%eax
 383:	83 78 04 00          	cmpl   $0x0,0x4(%eax)
 387:	74 02                	je     0x38b
 389:	5e                   	pop    %esi
 38a:	c3                   	ret    
 38b:	8b 00                	mov    (%eax),%eax
 38d:	8d 44 02 08          	lea    0x8(%edx,%eax,1),%eax
 391:	89 01                	mov    %eax,(%ecx)
 393:	5e                   	pop    %esi
 394:	c3                   	ret    
 395:	90                   	nop
 396:	55                   	push   %ebp
 397:	53                   	push   %ebx
 398:	57                   	push   %edi
 399:	56                   	push   %esi
 39a:	50                   	push   %eax
 39b:	8b 6c 24 1c          	mov    0x1c(%esp),%ebp
 39f:	0f af 6c 24 18       	imul   0x18(%esp),%ebp
 3a4:	31 c0                	xor    %eax,%eax
 3a6:	85 ed                	test   %ebp,%ebp
 3a8:	0f 8e f3 00 00 00    	jle    0x4a1
 3ae:	80 3d b0 0c 16 00 00 	cmpb   $0x0,0x160cb0
 3b5:	75 1b                	jne    0x3d2
 3b7:	c7 05 c0 0c 16 00 f8 	movl   $0xfff8,0x160cc0
 3be:	ff 00 00 
 3c1:	c7 05 c4 0c 16 00 00 	movl   $0x0,0x160cc4
 3c8:	00 00 00 
 3cb:	c6 05 b0 0c 16 00 01 	movb   $0x1,0x160cb0
 3d2:	8d 55 07             	lea    0x7(%ebp),%edx
 3d5:	83 e2 f8             	and    $0xfffffff8,%edx
 3d8:	8d b2 c8 0c 16 00    	lea    0x160cc8(%edx),%esi
 3de:	81 fe c0 0c 17 00    	cmp    $0x170cc0,%esi
 3e4:	0f 87 b7 00 00 00    	ja     0x4a1
 3ea:	83 3d c4 0c 16 00 00 	cmpl   $0x0,0x160cc4
 3f1:	8b 0d c0 0c 16 00    	mov    0x160cc0,%ecx
 3f7:	75 10                	jne    0x409
 3f9:	39 d1                	cmp    %edx,%ecx
 3fb:	72 0c                	jb     0x409
 3fd:	bb c0 0c 16 00       	mov    $0x160cc0,%ebx
 402:	b8 c8 0c 16 00       	mov    $0x160cc8,%eax
 407:	eb 36                	jmp    0x43f
 409:	89 2c 24             	mov    %ebp,(%esp)
 40c:	bb c0 0c 16 00       	mov    $0x160cc0,%ebx
 411:	90                   	nop
 412:	90                   	nop
 413:	90                   	nop
 414:	90                   	nop
 415:	90                   	nop
 416:	89 cf                	mov    %ecx,%edi
 418:	01 d9                	add    %ebx,%ecx
 41a:	8d 74 0a 10          	lea    0x10(%edx,%ecx,1),%esi
 41e:	81 fe c0 0c 17 00    	cmp    $0x170cc0,%esi
 424:	77 79                	ja     0x49f
 426:	89 dd                	mov    %ebx,%ebp
 428:	8d 5c 1f 08          	lea    0x8(%edi,%ebx,1),%ebx
 42c:	83 7b 04 00          	cmpl   $0x0,0x4(%ebx)
 430:	8b 0b                	mov    (%ebx),%ecx
 432:	75 e2                	jne    0x416
 434:	39 d1                	cmp    %edx,%ecx
 436:	72 de                	jb     0x416
 438:	8d 44 2f 10          	lea    0x10(%edi,%ebp,1),%eax
 43c:	8b 2c 24             	mov    (%esp),%ebp
 43f:	8d 7a 10             	lea    0x10(%edx),%edi
 442:	39 f9                	cmp    %edi,%ecx
 444:	72 10                	jb     0x456
 446:	29 d1                	sub    %edx,%ecx
 448:	83 c1 f8             	add    $0xfffffff8,%ecx
 44b:	89 0e                	mov    %ecx,(%esi)
 44d:	c7 46 04 00 00 00 00 	movl   $0x0,0x4(%esi)
 454:	89 13                	mov    %edx,(%ebx)
 456:	c7 43 04 01 00 00 00 	movl   $0x1,0x4(%ebx)
 45d:	85 ed                	test   %ebp,%ebp
 45f:	7e 40                	jle    0x4a1
 461:	89 ea                	mov    %ebp,%edx
 463:	83 e2 07             	and    $0x7,%edx
 466:	31 f6                	xor    %esi,%esi
 468:	83 fd 08             	cmp    $0x8,%ebp
 46b:	72 1f                	jb     0x48c
 46d:	83 e5 f8             	and    $0xfffffff8,%ebp
 470:	31 f6                	xor    %esi,%esi
 472:	90                   	nop
 473:	90                   	nop
 474:	90                   	nop
 475:	90                   	nop
 476:	c7 04 30 00 00 00 00 	movl   $0x0,(%eax,%esi,1)
 47d:	c7 44 30 04 00 00 00 	movl   $0x0,0x4(%eax,%esi,1)
 484:	00 
 485:	83 c6 08             	add    $0x8,%esi
 488:	39 f5                	cmp    %esi,%ebp
 48a:	75 ea                	jne    0x476
 48c:	85 d2                	test   %edx,%edx
 48e:	74 11                	je     0x4a1
 490:	01 c6                	add    %eax,%esi
 492:	90                   	nop
 493:	90                   	nop
 494:	90                   	nop
 495:	90                   	nop
 496:	c6 06 00             	movb   $0x0,(%esi)
 499:	46                   	inc    %esi
 49a:	4a                   	dec    %edx
 49b:	75 f9                	jne    0x496
 49d:	eb 02                	jmp    0x4a1
 49f:	31 c0                	xor    %eax,%eax
 4a1:	83 c4 04             	add    $0x4,%esp
 4a4:	5e                   	pop    %esi
 4a5:	5f                   	pop    %edi
 4a6:	5b                   	pop    %ebx
 4a7:	5d                   	pop    %ebp
 4a8:	c3                   	ret    
 4a9:	90                   	nop
 4aa:	90                   	nop
 4ab:	90                   	nop
 4ac:	90                   	nop
 4ad:	90                   	nop
 4ae:	90                   	nop
 4af:	90                   	nop
 4b0:	90                   	nop
 4b1:	90                   	nop
 4b2:	90                   	nop
 4b3:	90                   	nop
 4b4:	90                   	nop
 4b5:	90                   	nop
 4b6:	56                   	push   %esi
 4b7:	83 ec 14             	sub    $0x14,%esp
 4ba:	8b 54 24 20          	mov    0x20(%esp),%edx
 4be:	8b 74 24 1c          	mov    0x1c(%esp),%esi
 4c2:	89 34 24             	mov    %esi,(%esp)
 4c5:	c7 44 24 04 00 00 00 	movl   $0x40000000,0x4(%esp)
 4cc:	40 
 4cd:	c7 44 24 08 00 00 00 	movl   $0x0,0x8(%esp)
 4d4:	00 
 4d5:	c7 44 24 0c ff ff ff 	movl   $0xffffffff,0xc(%esp)
 4dc:	ff 
 4dd:	8d 44 24 24          	lea    0x24(%esp),%eax
 4e1:	89 44 24 10          	mov    %eax,0x10(%esp)
 4e5:	89 e1                	mov    %esp,%ecx
 4e7:	50                   	push   %eax
 4e8:	e8 19 00 00 00       	call   0x506
 4ed:	83 c4 04             	add    $0x4,%esp
 4f0:	8b 44 24 08          	mov    0x8(%esp),%eax
 4f4:	c6 04 06 00          	movb   $0x0,(%esi,%eax,1)
 4f8:	83 c4 14             	add    $0x14,%esp
 4fb:	5e                   	pop    %esi
 4fc:	c3                   	ret    
 4fd:	90                   	nop
 4fe:	90                   	nop
 4ff:	90                   	nop
 500:	90                   	nop
 501:	90                   	nop
 502:	90                   	nop
 503:	90                   	nop
 504:	90                   	nop
 505:	90                   	nop
 506:	55                   	push   %ebp
 507:	53                   	push   %ebx
 508:	57                   	push   %edi
 509:	56                   	push   %esi
 50a:	83 ec 20             	sub    $0x20,%esp
 50d:	89 cd                	mov    %ecx,%ebp
 50f:	8b 74 24 34          	mov    0x34(%esp),%esi
 513:	8d 41 08             	lea    0x8(%ecx),%eax
 516:	89 44 24 04          	mov    %eax,0x4(%esp)
 51a:	89 4c 24 08          	mov    %ecx,0x8(%esp)
 51e:	eb 14                	jmp    0x534
 520:	89 74 24 18          	mov    %esi,0x18(%esp)
 524:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 528:	8b 74 24 1c          	mov    0x1c(%esp),%esi
 52c:	83 c6 04             	add    $0x4,%esi
 52f:	8b 54 24 18          	mov    0x18(%esp),%edx
 533:	42                   	inc    %edx
 534:	0f b6 02             	movzbl (%edx),%eax
 537:	83 f8 25             	cmp    $0x25,%eax
 53a:	74 2a                	je     0x566
 53c:	85 c0                	test   %eax,%eax
 53e:	0f 84 cd 04 00 00    	je     0xa11
 544:	89 d7                	mov    %edx,%edi
 546:	88 44 24 0c          	mov    %al,0xc(%esp)
 54a:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 54d:	85 db                	test   %ebx,%ebx
 54f:	78 5a                	js     0x5ab
 551:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 555:	ba 01 00 00 00       	mov    $0x1,%edx
 55a:	b8 04 00 00 00       	mov    $0x4,%eax
 55f:	cd 81                	int    $0x81
 561:	eb 56                	jmp    0x5b9
 563:	90                   	nop
 564:	90                   	nop
 565:	90                   	nop
 566:	0f be 4a 01          	movsbl 0x1(%edx),%ecx
 56a:	85 c9                	test   %ecx,%ecx
 56c:	0f 84 9f 04 00 00    	je     0xa11
 572:	42                   	inc    %edx
 573:	8d 41 9d             	lea    -0x63(%ecx),%eax
 576:	83 f8 15             	cmp    $0x15,%eax
 579:	77 4c                	ja     0x5c7
 57b:	ff 24 85 50 0c 16 00 	jmp    *0x160c50(,%eax,4)
 582:	89 d7                	mov    %edx,%edi
 584:	0f b6 06             	movzbl (%esi),%eax
 587:	88 44 24 0c          	mov    %al,0xc(%esp)
 58b:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 58e:	85 db                	test   %ebx,%ebx
 590:	0f 88 0d 02 00 00    	js     0x7a3
 596:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 59a:	ba 01 00 00 00       	mov    $0x1,%edx
 59f:	b8 04 00 00 00       	mov    $0x4,%eax
 5a4:	cd 81                	int    $0x81
 5a6:	e9 06 02 00 00       	jmp    0x7b1
 5ab:	8b 4d 08             	mov    0x8(%ebp),%ecx
 5ae:	3b 4d 04             	cmp    0x4(%ebp),%ecx
 5b1:	7d 0c                	jge    0x5bf
 5b3:	8b 55 00             	mov    0x0(%ebp),%edx
 5b6:	88 04 0a             	mov    %al,(%edx,%ecx,1)
 5b9:	8b 44 24 04          	mov    0x4(%esp),%eax
 5bd:	ff 00                	incl   (%eax)
 5bf:	89 fa                	mov    %edi,%edx
 5c1:	42                   	inc    %edx
 5c2:	e9 6d ff ff ff       	jmp    0x534
 5c7:	83 f9 25             	cmp    $0x25,%ecx
 5ca:	75 29                	jne    0x5f5
 5cc:	c6 44 24 0c 25       	movb   $0x25,0xc(%esp)
 5d1:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 5d4:	85 db                	test   %ebx,%ebx
 5d6:	0f 88 30 03 00 00    	js     0x90c
 5dc:	89 d7                	mov    %edx,%edi
 5de:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 5e2:	ba 01 00 00 00       	mov    $0x1,%edx
 5e7:	b8 04 00 00 00       	mov    $0x4,%eax
 5ec:	cd 81                	int    $0x81
 5ee:	89 fa                	mov    %edi,%edx
 5f0:	e9 26 03 00 00       	jmp    0x91b
 5f5:	c6 44 24 0c 25       	movb   $0x25,0xc(%esp)
 5fa:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 5fd:	85 db                	test   %ebx,%ebx
 5ff:	0f 88 48 01 00 00    	js     0x74d
 605:	89 54 24 18          	mov    %edx,0x18(%esp)
 609:	89 cf                	mov    %ecx,%edi
 60b:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 60f:	ba 01 00 00 00       	mov    $0x1,%edx
 614:	b8 04 00 00 00       	mov    $0x4,%eax
 619:	cd 81                	int    $0x81
 61b:	89 f9                	mov    %edi,%ecx
 61d:	8b 54 24 18          	mov    0x18(%esp),%edx
 621:	e9 3a 01 00 00       	jmp    0x760
 626:	89 54 24 18          	mov    %edx,0x18(%esp)
 62a:	8b 2e                	mov    (%esi),%ebp
 62c:	85 ed                	test   %ebp,%ebp
 62e:	89 74 24 1c          	mov    %esi,0x1c(%esp)
 632:	0f 88 87 01 00 00    	js     0x7bf
 638:	0f 84 e9 02 00 00    	je     0x927
 63e:	31 f6                	xor    %esi,%esi
 640:	bb cd cc cc cc       	mov    $0xcccccccd,%ebx
 645:	90                   	nop
 646:	89 e8                	mov    %ebp,%eax
 648:	f7 e3                	mul    %ebx
 64a:	c1 ea 03             	shr    $0x3,%edx
 64d:	8d 04 12             	lea    (%edx,%edx,1),%eax
 650:	8d 04 80             	lea    (%eax,%eax,4),%eax
 653:	89 e9                	mov    %ebp,%ecx
 655:	29 c1                	sub    %eax,%ecx
 657:	80 c9 30             	or     $0x30,%cl
 65a:	88 4c 34 0c          	mov    %cl,0xc(%esp,%esi,1)
 65e:	46                   	inc    %esi
 65f:	83 fd 09             	cmp    $0x9,%ebp
 662:	89 d5                	mov    %edx,%ebp
 664:	77 e0                	ja     0x646
 666:	e9 c6 02 00 00       	jmp    0x931
 66b:	89 54 24 18          	mov    %edx,0x18(%esp)
 66f:	89 74 24 1c          	mov    %esi,0x1c(%esp)
 673:	8b 06                	mov    (%esi),%eax
 675:	85 c0                	test   %eax,%eax
 677:	b9 a8 0c 16 00       	mov    $0x160ca8,%ecx
 67c:	74 02                	je     0x680
 67e:	89 c1                	mov    %eax,%ecx
 680:	ba ff ff ff ff       	mov    $0xffffffff,%edx
 685:	31 f6                	xor    %esi,%esi
 687:	90                   	nop
 688:	90                   	nop
 689:	90                   	nop
 68a:	90                   	nop
 68b:	90                   	nop
 68c:	90                   	nop
 68d:	90                   	nop
 68e:	90                   	nop
 68f:	90                   	nop
 690:	90                   	nop
 691:	90                   	nop
 692:	90                   	nop
 693:	90                   	nop
 694:	90                   	nop
 695:	90                   	nop
 696:	89 f0                	mov    %esi,%eax
 698:	80 7c 11 01 00       	cmpb   $0x0,0x1(%ecx,%edx,1)
 69d:	8d 52 01             	lea    0x1(%edx),%edx
 6a0:	8d 76 01             	lea    0x1(%esi),%esi
 6a3:	75 f1                	jne    0x696
 6a5:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 6a8:	85 db                	test   %ebx,%ebx
 6aa:	0f 88 38 01 00 00    	js     0x7e8
 6b0:	b8 04 00 00 00       	mov    $0x4,%eax
 6b5:	cd 81                	int    $0x81
 6b7:	8b 44 24 04          	mov    0x4(%esp),%eax
 6bb:	01 10                	add    %edx,(%eax)
 6bd:	e9 66 fe ff ff       	jmp    0x528
 6c2:	89 54 24 18          	mov    %edx,0x18(%esp)
 6c6:	89 74 24 1c          	mov    %esi,0x1c(%esp)
 6ca:	8b 0e                	mov    (%esi),%ecx
 6cc:	85 c9                	test   %ecx,%ecx
 6ce:	0f 84 8c 01 00 00    	je     0x860
 6d4:	31 f6                	xor    %esi,%esi
 6d6:	bd cd cc cc cc       	mov    $0xcccccccd,%ebp
 6db:	90                   	nop
 6dc:	90                   	nop
 6dd:	90                   	nop
 6de:	90                   	nop
 6df:	90                   	nop
 6e0:	90                   	nop
 6e1:	90                   	nop
 6e2:	90                   	nop
 6e3:	90                   	nop
 6e4:	90                   	nop
 6e5:	90                   	nop
 6e6:	89 c8                	mov    %ecx,%eax
 6e8:	f7 e5                	mul    %ebp
 6ea:	c1 ea 03             	shr    $0x3,%edx
 6ed:	8d 04 12             	lea    (%edx,%edx,1),%eax
 6f0:	8d 04 80             	lea    (%eax,%eax,4),%eax
 6f3:	89 cb                	mov    %ecx,%ebx
 6f5:	29 c3                	sub    %eax,%ebx
 6f7:	80 cb 30             	or     $0x30,%bl
 6fa:	88 5c 34 0c          	mov    %bl,0xc(%esp,%esi,1)
 6fe:	46                   	inc    %esi
 6ff:	83 f9 09             	cmp    $0x9,%ecx
 702:	89 d1                	mov    %edx,%ecx
 704:	77 e0                	ja     0x6e6
 706:	e9 5f 01 00 00       	jmp    0x86a
 70b:	89 f0                	mov    %esi,%eax
 70d:	89 d6                	mov    %edx,%esi
 70f:	89 44 24 1c          	mov    %eax,0x1c(%esp)
 713:	8b 00                	mov    (%eax),%eax
 715:	85 c0                	test   %eax,%eax
 717:	0f 84 94 01 00 00    	je     0x8b1
 71d:	31 ed                	xor    %ebp,%ebp
 71f:	eb 1d                	jmp    0x73e
 721:	90                   	nop
 722:	90                   	nop
 723:	90                   	nop
 724:	90                   	nop
 725:	90                   	nop
 726:	83 c1 57             	add    $0x57,%ecx
 729:	88 4c 2c 0c          	mov    %cl,0xc(%esp,%ebp,1)
 72d:	45                   	inc    %ebp
 72e:	89 c1                	mov    %eax,%ecx
 730:	c1 e9 04             	shr    $0x4,%ecx
 733:	83 f8 0f             	cmp    $0xf,%eax
 736:	89 c8                	mov    %ecx,%eax
 738:	0f 86 a6 01 00 00    	jbe    0x8e4
 73e:	89 c1                	mov    %eax,%ecx
 740:	83 e1 0f             	and    $0xf,%ecx
 743:	83 f9 0a             	cmp    $0xa,%ecx
 746:	73 de                	jae    0x726
 748:	83 c9 30             	or     $0x30,%ecx
 74b:	eb dc                	jmp    0x729
 74d:	8b 45 08             	mov    0x8(%ebp),%eax
 750:	3b 45 04             	cmp    0x4(%ebp),%eax
 753:	7d 31                	jge    0x786
 755:	89 cf                	mov    %ecx,%edi
 757:	8b 4d 00             	mov    0x0(%ebp),%ecx
 75a:	c6 04 01 25          	movb   $0x25,(%ecx,%eax,1)
 75e:	89 f9                	mov    %edi,%ecx
 760:	8b 45 08             	mov    0x8(%ebp),%eax
 763:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 766:	40                   	inc    %eax
 767:	89 45 08             	mov    %eax,0x8(%ebp)
 76a:	88 4c 24 0c          	mov    %cl,0xc(%esp)
 76e:	85 db                	test   %ebx,%ebx
 770:	78 14                	js     0x786
 772:	89 d7                	mov    %edx,%edi
 774:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 778:	ba 01 00 00 00       	mov    $0x1,%edx
 77d:	b8 04 00 00 00       	mov    $0x4,%eax
 782:	cd 81                	int    $0x81
 784:	eb 0f                	jmp    0x795
 786:	3b 45 04             	cmp    0x4(%ebp),%eax
 789:	7d 12                	jge    0x79d
 78b:	89 d7                	mov    %edx,%edi
 78d:	89 ca                	mov    %ecx,%edx
 78f:	8b 4d 00             	mov    0x0(%ebp),%ecx
 792:	88 14 01             	mov    %dl,(%ecx,%eax,1)
 795:	8b 44 24 04          	mov    0x4(%esp),%eax
 799:	ff 00                	incl   (%eax)
 79b:	89 fa                	mov    %edi,%edx
 79d:	42                   	inc    %edx
 79e:	e9 91 fd ff ff       	jmp    0x534
 7a3:	8b 4d 08             	mov    0x8(%ebp),%ecx
 7a6:	3b 4d 04             	cmp    0x4(%ebp),%ecx
 7a9:	7d 0c                	jge    0x7b7
 7ab:	8b 55 00             	mov    0x0(%ebp),%edx
 7ae:	88 04 0a             	mov    %al,(%edx,%ecx,1)
 7b1:	8b 44 24 04          	mov    0x4(%esp),%eax
 7b5:	ff 00                	incl   (%eax)
 7b7:	83 c6 04             	add    $0x4,%esi
 7ba:	e9 00 fe ff ff       	jmp    0x5bf
 7bf:	c6 44 24 0c 2d       	movb   $0x2d,0xc(%esp)
 7c4:	8b 44 24 08          	mov    0x8(%esp),%eax
 7c8:	8b 58 0c             	mov    0xc(%eax),%ebx
 7cb:	85 db                	test   %ebx,%ebx
 7cd:	0f 88 ae 01 00 00    	js     0x981
 7d3:	8d 4c 24 0c          	lea    0xc(%esp),%ecx
 7d7:	ba 01 00 00 00       	mov    $0x1,%edx
 7dc:	b8 04 00 00 00       	mov    $0x4,%eax
 7e1:	cd 81                	int    $0x81
 7e3:	e9 a7 01 00 00       	jmp    0x98f
 7e8:	8b 75 08             	mov    0x8(%ebp),%esi
 7eb:	01 d6                	add    %edx,%esi
 7ed:	3b 75 04             	cmp    0x4(%ebp),%esi
 7f0:	0f 8f 32 fd ff ff    	jg     0x528
 7f6:	85 d2                	test   %edx,%edx
 7f8:	74 5b                	je     0x855
 7fa:	31 f6                	xor    %esi,%esi
 7fc:	83 fa 01             	cmp    $0x1,%edx
 7ff:	74 3a                	je     0x83b
 801:	83 e0 fe             	and    $0xfffffffe,%eax
 804:	31 f6                	xor    %esi,%esi
 806:	0f b6 1c 31          	movzbl (%ecx,%esi,1),%ebx
 80a:	8b 7c 24 08          	mov    0x8(%esp),%edi
 80e:	8b 2f                	mov    (%edi),%ebp
 810:	8b 7c 24 08          	mov    0x8(%esp),%edi
 814:	03 6f 08             	add    0x8(%edi),%ebp
 817:	88 1c 2e             	mov    %bl,(%esi,%ebp,1)
 81a:	8b 7c 24 08          	mov    0x8(%esp),%edi
 81e:	8b 2f                	mov    (%edi),%ebp
 820:	8b 7c 24 08          	mov    0x8(%esp),%edi
 824:	03 6f 08             	add    0x8(%edi),%ebp
 827:	0f b6 5c 31 01       	movzbl 0x1(%ecx,%esi,1),%ebx
 82c:	88 5c 2e 01          	mov    %bl,0x1(%esi,%ebp,1)
 830:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 834:	83 c6 02             	add    $0x2,%esi
 837:	39 f0                	cmp    %esi,%eax
 839:	75 cb                	jne    0x806
 83b:	f6 c2 01             	test   $0x1,%dl
 83e:	74 0d                	je     0x84d
 840:	0f b6 04 31          	movzbl (%ecx,%esi,1),%eax
 844:	8b 4d 00             	mov    0x0(%ebp),%ecx
 847:	03 75 08             	add    0x8(%ebp),%esi
 84a:	88 04 31             	mov    %al,(%ecx,%esi,1)
 84d:	8b 44 24 04          	mov    0x4(%esp),%eax
 851:	03 10                	add    (%eax),%edx
 853:	89 d6                	mov    %edx,%esi
 855:	8b 44 24 04          	mov    0x4(%esp),%eax
 859:	89 30                	mov    %esi,(%eax)
 85b:	e9 c8 fc ff ff       	jmp    0x528
 860:	c6 44 24 0c 30       	movb   $0x30,0xc(%esp)
 865:	be 01 00 00 00       	mov    $0x1,%esi
 86a:	8d 4c 24 03          	lea    0x3(%esp),%ecx
 86e:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 872:	eb 1c                	jmp    0x890
 874:	90                   	nop
 875:	90                   	nop
 876:	ba 01 00 00 00       	mov    $0x1,%edx
 87b:	b8 04 00 00 00       	mov    $0x4,%eax
 880:	cd 81                	int    $0x81
 882:	8b 44 24 04          	mov    0x4(%esp),%eax
 886:	ff 00                	incl   (%eax)
 888:	85 f6                	test   %esi,%esi
 88a:	0f 84 98 fc ff ff    	je     0x528
 890:	0f b6 44 34 0b       	movzbl 0xb(%esp,%esi,1),%eax
 895:	4e                   	dec    %esi
 896:	88 44 24 03          	mov    %al,0x3(%esp)
 89a:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 89d:	85 db                	test   %ebx,%ebx
 89f:	79 d5                	jns    0x876
 8a1:	8b 7d 08             	mov    0x8(%ebp),%edi
 8a4:	3b 7d 04             	cmp    0x4(%ebp),%edi
 8a7:	7d df                	jge    0x888
 8a9:	8b 55 00             	mov    0x0(%ebp),%edx
 8ac:	88 04 3a             	mov    %al,(%edx,%edi,1)
 8af:	eb d1                	jmp    0x882
 8b1:	c6 44 24 0c 30       	movb   $0x30,0xc(%esp)
 8b6:	bd 01 00 00 00       	mov    $0x1,%ebp
 8bb:	eb 27                	jmp    0x8e4
 8bd:	90                   	nop
 8be:	90                   	nop
 8bf:	90                   	nop
 8c0:	90                   	nop
 8c1:	90                   	nop
 8c2:	90                   	nop
 8c3:	90                   	nop
 8c4:	90                   	nop
 8c5:	90                   	nop
 8c6:	8d 4c 24 03          	lea    0x3(%esp),%ecx
 8ca:	ba 01 00 00 00       	mov    $0x1,%edx
 8cf:	b8 04 00 00 00       	mov    $0x4,%eax
 8d4:	cd 81                	int    $0x81
 8d6:	8b 44 24 04          	mov    0x4(%esp),%eax
 8da:	ff 00                	incl   (%eax)
 8dc:	85 ed                	test   %ebp,%ebp
 8de:	0f 84 3c fc ff ff    	je     0x520
 8e4:	0f b6 44 2c 0b       	movzbl 0xb(%esp,%ebp,1),%eax
 8e9:	4d                   	dec    %ebp
 8ea:	88 44 24 03          	mov    %al,0x3(%esp)
 8ee:	8b 54 24 08          	mov    0x8(%esp),%edx
 8f2:	8b 5a 0c             	mov    0xc(%edx),%ebx
 8f5:	85 db                	test   %ebx,%ebx
 8f7:	79 cd                	jns    0x8c6
 8f9:	8b 4a 08             	mov    0x8(%edx),%ecx
 8fc:	3b 4a 04             	cmp    0x4(%edx),%ecx
 8ff:	7d db                	jge    0x8dc
 901:	8b 54 24 08          	mov    0x8(%esp),%edx
 905:	8b 12                	mov    (%edx),%edx
 907:	88 04 0a             	mov    %al,(%edx,%ecx,1)
 90a:	eb ca                	jmp    0x8d6
 90c:	8b 45 08             	mov    0x8(%ebp),%eax
 90f:	3b 45 04             	cmp    0x4(%ebp),%eax
 912:	7d 0d                	jge    0x921
 914:	8b 4d 00             	mov    0x0(%ebp),%ecx
 917:	c6 04 01 25          	movb   $0x25,(%ecx,%eax,1)
 91b:	8b 44 24 04          	mov    0x4(%esp),%eax
 91f:	ff 00                	incl   (%eax)
 921:	42                   	inc    %edx
 922:	e9 0d fc ff ff       	jmp    0x534
 927:	c6 44 24 0c 30       	movb   $0x30,0xc(%esp)
 92c:	be 01 00 00 00       	mov    $0x1,%esi
 931:	8d 4c 24 03          	lea    0x3(%esp),%ecx
 935:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 939:	eb 25                	jmp    0x960
 93b:	90                   	nop
 93c:	90                   	nop
 93d:	90                   	nop
 93e:	90                   	nop
 93f:	90                   	nop
 940:	90                   	nop
 941:	90                   	nop
 942:	90                   	nop
 943:	90                   	nop
 944:	90                   	nop
 945:	90                   	nop
 946:	ba 01 00 00 00       	mov    $0x1,%edx
 94b:	b8 04 00 00 00       	mov    $0x4,%eax
 950:	cd 81                	int    $0x81
 952:	8b 44 24 04          	mov    0x4(%esp),%eax
 956:	ff 00                	incl   (%eax)
 958:	85 f6                	test   %esi,%esi
 95a:	0f 84 c8 fb ff ff    	je     0x528
 960:	0f b6 44 34 0b       	movzbl 0xb(%esp,%esi,1),%eax
 965:	4e                   	dec    %esi
 966:	88 44 24 03          	mov    %al,0x3(%esp)
 96a:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 96d:	85 db                	test   %ebx,%ebx
 96f:	79 d5                	jns    0x946
 971:	8b 7d 08             	mov    0x8(%ebp),%edi
 974:	3b 7d 04             	cmp    0x4(%ebp),%edi
 977:	7d df                	jge    0x958
 979:	8b 55 00             	mov    0x0(%ebp),%edx
 97c:	88 04 3a             	mov    %al,(%edx,%edi,1)
 97f:	eb d1                	jmp    0x952
 981:	8b 78 08             	mov    0x8(%eax),%edi
 984:	3b 78 04             	cmp    0x4(%eax),%edi
 987:	7d 0f                	jge    0x998
 989:	8b 00                	mov    (%eax),%eax
 98b:	c6 04 38 2d          	movb   $0x2d,(%eax,%edi,1)
 98f:	8b 44 24 04          	mov    0x4(%esp),%eax
 993:	8b 38                	mov    (%eax),%edi
 995:	47                   	inc    %edi
 996:	89 38                	mov    %edi,(%eax)
 998:	f7 dd                	neg    %ebp
 99a:	31 f6                	xor    %esi,%esi
 99c:	90                   	nop
 99d:	90                   	nop
 99e:	90                   	nop
 99f:	90                   	nop
 9a0:	90                   	nop
 9a1:	90                   	nop
 9a2:	90                   	nop
 9a3:	90                   	nop
 9a4:	90                   	nop
 9a5:	90                   	nop
 9a6:	89 e8                	mov    %ebp,%eax
 9a8:	ba cd cc cc cc       	mov    $0xcccccccd,%edx
 9ad:	f7 e2                	mul    %edx
 9af:	c1 ea 03             	shr    $0x3,%edx
 9b2:	8d 04 12             	lea    (%edx,%edx,1),%eax
 9b5:	8d 04 80             	lea    (%eax,%eax,4),%eax
 9b8:	89 eb                	mov    %ebp,%ebx
 9ba:	29 c3                	sub    %eax,%ebx
 9bc:	80 cb 30             	or     $0x30,%bl
 9bf:	88 5c 34 0c          	mov    %bl,0xc(%esp,%esi,1)
 9c3:	46                   	inc    %esi
 9c4:	83 fd 09             	cmp    $0x9,%ebp
 9c7:	89 d5                	mov    %edx,%ebp
 9c9:	77 db                	ja     0x9a6
 9cb:	8d 4c 24 03          	lea    0x3(%esp),%ecx
 9cf:	8b 6c 24 08          	mov    0x8(%esp),%ebp
 9d3:	eb 1e                	jmp    0x9f3
 9d5:	90                   	nop
 9d6:	ba 01 00 00 00       	mov    $0x1,%edx
 9db:	b8 04 00 00 00       	mov    $0x4,%eax
 9e0:	cd 81                	int    $0x81
 9e2:	8b 44 24 04          	mov    0x4(%esp),%eax
 9e6:	8b 38                	mov    (%eax),%edi
 9e8:	47                   	inc    %edi
 9e9:	89 38                	mov    %edi,(%eax)
 9eb:	85 f6                	test   %esi,%esi
 9ed:	0f 84 35 fb ff ff    	je     0x528
 9f3:	0f b6 44 34 0b       	movzbl 0xb(%esp,%esi,1),%eax
 9f8:	4e                   	dec    %esi
 9f9:	88 44 24 03          	mov    %al,0x3(%esp)
 9fd:	8b 5d 0c             	mov    0xc(%ebp),%ebx
 a00:	85 db                	test   %ebx,%ebx
 a02:	79 d2                	jns    0x9d6
 a04:	3b 7d 04             	cmp    0x4(%ebp),%edi
 a07:	7d e2                	jge    0x9eb
 a09:	8b 55 00             	mov    0x0(%ebp),%edx
 a0c:	88 04 3a             	mov    %al,(%edx,%edi,1)
 a0f:	eb d1                	jmp    0x9e2
 a11:	8b 44 24 04          	mov    0x4(%esp),%eax
 a15:	8b 00                	mov    (%eax),%eax
 a17:	83 c4 20             	add    $0x20,%esp
 a1a:	5e                   	pop    %esi
 a1b:	5f                   	pop    %edi
 a1c:	5b                   	pop    %ebx
 a1d:	5d                   	pop    %ebp
 a1e:	c3                   	ret    
 a1f:	90                   	nop
 a20:	90                   	nop
 a21:	90                   	nop
 a22:	90                   	nop
 a23:	90                   	nop
 a24:	90                   	nop
 a25:	90                   	nop
 a26:	83 ec 14             	sub    $0x14,%esp
 a29:	8b 54 24 18          	mov    0x18(%esp),%edx
 a2d:	c7 04 24 00 00 00 00 	movl   $0x0,(%esp)
 a34:	c7 44 24 04 00 00 00 	movl   $0x0,0x4(%esp)
 a3b:	00 
 a3c:	c7 44 24 08 00 00 00 	movl   $0x0,0x8(%esp)
 a43:	00 
 a44:	c7 44 24 0c 01 00 00 	movl   $0x1,0xc(%esp)
 a4b:	00 
 a4c:	8d 44 24 1c          	lea    0x1c(%esp),%eax
 a50:	89 44 24 10          	mov    %eax,0x10(%esp)
 a54:	89 e1                	mov    %esp,%ecx
 a56:	50                   	push   %eax
 a57:	e8 aa fa ff ff       	call   0x506
 a5c:	83 c4 18             	add    $0x18,%esp
 a5f:	c3                   	ret    
 a60:	90                   	nop
 a61:	90                   	nop
 a62:	90                   	nop
 a63:	90                   	nop
 a64:	90                   	nop
 a65:	90                   	nop
 a66:	b8 ff ff ff ff       	mov    $0xffffffff,%eax
 a6b:	8b 4c 24 04          	mov    0x4(%esp),%ecx
 a6f:	90                   	nop
 a70:	90                   	nop
 a71:	90                   	nop
 a72:	90                   	nop
 a73:	90                   	nop
 a74:	90                   	nop
 a75:	90                   	nop
 a76:	80 7c 01 01 00       	cmpb   $0x0,0x1(%ecx,%eax,1)
 a7b:	8d 40 01             	lea    0x1(%eax),%eax
 a7e:	75 f6                	jne    0xa76
 a80:	c3                   	ret    
 a81:	90                   	nop
 a82:	90                   	nop
 a83:	90                   	nop
 a84:	90                   	nop
 a85:	90                   	nop
 a86:	53                   	push   %ebx
 a87:	31 c9                	xor    %ecx,%ecx
 a89:	8b 54 24 0c          	mov    0xc(%esp),%edx
 a8d:	8b 44 24 08          	mov    0x8(%esp),%eax
 a91:	90                   	nop
 a92:	90                   	nop
 a93:	90                   	nop
 a94:	90                   	nop
 a95:	90                   	nop
 a96:	0f b6 1c 0a          	movzbl (%edx,%ecx,1),%ebx
 a9a:	88 1c 08             	mov    %bl,(%eax,%ecx,1)
 a9d:	41                   	inc    %ecx
 a9e:	84 db                	test   %bl,%bl
 aa0:	75 f4                	jne    0xa96
 aa2:	5b                   	pop    %ebx
 aa3:	c3                   	ret    
 aa4:	90                   	nop
 aa5:	90                   	nop
 aa6:	53                   	push   %ebx
 aa7:	57                   	push   %edi
 aa8:	56                   	push   %esi
 aa9:	8b 4c 24 18          	mov    0x18(%esp),%ecx
 aad:	8b 44 24 10          	mov    0x10(%esp),%eax
 ab1:	85 c9                	test   %ecx,%ecx
 ab3:	7e 23                	jle    0xad8
 ab5:	8b 74 24 14          	mov    0x14(%esp),%esi
 ab9:	31 d2                	xor    %edx,%edx
 abb:	90                   	nop
 abc:	90                   	nop
 abd:	90                   	nop
 abe:	90                   	nop
 abf:	90                   	nop
 ac0:	90                   	nop
 ac1:	90                   	nop
 ac2:	90                   	nop
 ac3:	90                   	nop
 ac4:	90                   	nop
 ac5:	90                   	nop
 ac6:	0f b6 1c 16          	movzbl (%esi,%edx,1),%ebx
 aca:	84 db                	test   %bl,%bl
 acc:	74 0c                	je     0xada
 ace:	88 1c 10             	mov    %bl,(%eax,%edx,1)
 ad1:	42                   	inc    %edx
 ad2:	39 d1                	cmp    %edx,%ecx
 ad4:	75 f0                	jne    0xac6
 ad6:	eb 54                	jmp    0xb2c
 ad8:	31 d2                	xor    %edx,%edx
 ada:	39 ca                	cmp    %ecx,%edx
 adc:	7d 4e                	jge    0xb2c
 ade:	89 cf                	mov    %ecx,%edi
 ae0:	29 d7                	sub    %edx,%edi
 ae2:	89 d6                	mov    %edx,%esi
 ae4:	f7 d6                	not    %esi
 ae6:	01 ce                	add    %ecx,%esi
 ae8:	83 e7 07             	and    $0x7,%edi
 aeb:	74 11                	je     0xafe
 aed:	90                   	nop
 aee:	90                   	nop
 aef:	90                   	nop
 af0:	90                   	nop
 af1:	90                   	nop
 af2:	90                   	nop
 af3:	90                   	nop
 af4:	90                   	nop
 af5:	90                   	nop
 af6:	c6 04 10 00          	movb   $0x0,(%eax,%edx,1)
 afa:	42                   	inc    %edx
 afb:	4f                   	dec    %edi
 afc:	75 f8                	jne    0xaf6
 afe:	83 fe 07             	cmp    $0x7,%esi
 b01:	72 29                	jb     0xb2c
 b03:	29 d1                	sub    %edx,%ecx
 b05:	8d 54 02 07          	lea    0x7(%edx,%eax,1),%edx
 b09:	90                   	nop
 b0a:	90                   	nop
 b0b:	90                   	nop
 b0c:	90                   	nop
 b0d:	90                   	nop
 b0e:	90                   	nop
 b0f:	90                   	nop
 b10:	90                   	nop
 b11:	90                   	nop
 b12:	90                   	nop
 b13:	90                   	nop
 b14:	90                   	nop
 b15:	90                   	nop
 b16:	c7 42 f9 00 00 00 00 	movl   $0x0,-0x7(%edx)
 b1d:	c7 42 fd 00 00 00 00 	movl   $0x0,-0x3(%edx)
 b24:	83 c2 08             	add    $0x8,%edx
 b27:	83 c1 f8             	add    $0xfffffff8,%ecx
 b2a:	75 ea                	jne    0xb16
 b2c:	5e                   	pop    %esi
 b2d:	5f                   	pop    %edi
 b2e:	5b                   	pop    %ebx
 b2f:	c3                   	ret    
 b30:	90                   	nop
 b31:	90                   	nop
 b32:	90                   	nop
 b33:	90                   	nop
 b34:	90                   	nop
 b35:	90                   	nop
 b36:	8b 4c 24 08          	mov    0x8(%esp),%ecx
 b3a:	8b 54 24 04          	mov    0x4(%esp),%edx
 b3e:	0f b6 02             	movzbl (%edx),%eax
 b41:	84 c0                	test   %al,%al
 b43:	74 0e                	je     0xb53
 b45:	42                   	inc    %edx
 b46:	3a 01                	cmp    (%ecx),%al
 b48:	75 0b                	jne    0xb55
 b4a:	41                   	inc    %ecx
 b4b:	0f b6 02             	movzbl (%edx),%eax
 b4e:	42                   	inc    %edx
 b4f:	84 c0                	test   %al,%al
 b51:	75 f3                	jne    0xb46
 b53:	31 c0                	xor    %eax,%eax
 b55:	0f b6 c0             	movzbl %al,%eax
 b58:	0f b6 09             	movzbl (%ecx),%ecx
 b5b:	29 c8                	sub    %ecx,%eax
 b5d:	c3                   	ret    
 b5e:	90                   	nop
 b5f:	90                   	nop
 b60:	90                   	nop
 b61:	90                   	nop
 b62:	90                   	nop
 b63:	90                   	nop
 b64:	90                   	nop
 b65:	90                   	nop
 b66:	53                   	push   %ebx
 b67:	57                   	push   %edi
 b68:	56                   	push   %esi
 b69:	8b 4c 24 18          	mov    0x18(%esp),%ecx
 b6d:	85 c9                	test   %ecx,%ecx
 b6f:	7e 30                	jle    0xba1
 b71:	8b 54 24 14          	mov    0x14(%esp),%edx
 b75:	8b 74 24 10          	mov    0x10(%esp),%esi
 b79:	49                   	dec    %ecx
 b7a:	31 ff                	xor    %edi,%edi
 b7c:	90                   	nop
 b7d:	90                   	nop
 b7e:	90                   	nop
 b7f:	90                   	nop
 b80:	90                   	nop
 b81:	90                   	nop
 b82:	90                   	nop
 b83:	90                   	nop
 b84:	90                   	nop
 b85:	90                   	nop
 b86:	0f b6 1c 3e          	movzbl (%esi,%edi,1),%ebx
 b8a:	0f b6 04 3a          	movzbl (%edx,%edi,1),%eax
 b8e:	38 c3                	cmp    %al,%bl
 b90:	75 13                	jne    0xba5
 b92:	31 c0                	xor    %eax,%eax
 b94:	85 db                	test   %ebx,%ebx
 b96:	74 11                	je     0xba9
 b98:	39 f9                	cmp    %edi,%ecx
 b9a:	8d 7f 01             	lea    0x1(%edi),%edi
 b9d:	75 e7                	jne    0xb86
 b9f:	eb 08                	jmp    0xba9
 ba1:	31 c0                	xor    %eax,%eax
 ba3:	eb 04                	jmp    0xba9
 ba5:	29 c3                	sub    %eax,%ebx
 ba7:	89 d8                	mov    %ebx,%eax
 ba9:	5e                   	pop    %esi
 baa:	5f                   	pop    %edi
 bab:	5b                   	pop    %ebx
 bac:	c3                   	ret    
 bad:	90                   	nop
 bae:	90                   	nop
 baf:	90                   	nop
 bb0:	90                   	nop
 bb1:	90                   	nop
 bb2:	90                   	nop
 bb3:	90                   	nop
 bb4:	90                   	nop
 bb5:	90                   	nop
 bb6:	53                   	push   %ebx
 bb7:	56                   	push   %esi
 bb8:	8b 4c 24 10          	mov    0x10(%esp),%ecx
 bbc:	8b 44 24 0c          	mov    0xc(%esp),%eax
 bc0:	89 c2                	mov    %eax,%edx
 bc2:	90                   	nop
 bc3:	90                   	nop
 bc4:	90                   	nop
 bc5:	90                   	nop
 bc6:	80 3a 00             	cmpb   $0x0,(%edx)
 bc9:	8d 52 01             	lea    0x1(%edx),%edx
 bcc:	75 f8                	jne    0xbc6
 bce:	31 f6                	xor    %esi,%esi
 bd0:	90                   	nop
 bd1:	90                   	nop
 bd2:	90                   	nop
 bd3:	90                   	nop
 bd4:	90                   	nop
 bd5:	90                   	nop
 bd6:	0f b6 1c 31          	movzbl (%ecx,%esi,1),%ebx
 bda:	88 5c 32 ff          	mov    %bl,-0x1(%edx,%esi,1)
 bde:	46                   	inc    %esi
 bdf:	84 db                	test   %bl,%bl
 be1:	75 f3                	jne    0xbd6
 be3:	5e                   	pop    %esi
 be4:	5b                   	pop    %ebx
 be5:	c3                   	ret    
 be6:	53                   	push   %ebx
 be7:	57                   	push   %edi
 be8:	56                   	push   %esi
 be9:	8b 74 24 18          	mov    0x18(%esp),%esi
 bed:	8b 44 24 10          	mov    0x10(%esp),%eax
 bf1:	85 f6                	test   %esi,%esi
 bf3:	7e 6d                	jle    0xc62
 bf5:	8b 4c 24 14          	mov    0x14(%esp),%ecx
 bf9:	89 f2                	mov    %esi,%edx
 bfb:	83 e2 03             	and    $0x3,%edx
 bfe:	31 ff                	xor    %edi,%edi
 c00:	83 fe 04             	cmp    $0x4,%esi
 c03:	72 3a                	jb     0xc3f
 c05:	83 e6 fc             	and    $0xfffffffc,%esi
 c08:	31 ff                	xor    %edi,%edi
 c0a:	90                   	nop
 c0b:	90                   	nop
 c0c:	90                   	nop
 c0d:	90                   	nop
 c0e:	90                   	nop
 c0f:	90                   	nop
 c10:	90                   	nop
 c11:	90                   	nop
 c12:	90                   	nop
 c13:	90                   	nop
 c14:	90                   	nop
 c15:	90                   	nop
 c16:	0f b6 1c 39          	movzbl (%ecx,%edi,1),%ebx
 c1a:	88 1c 38             	mov    %bl,(%eax,%edi,1)
 c1d:	0f b6 5c 39 01       	movzbl 0x1(%ecx,%edi,1),%ebx
 c22:	88 5c 38 01          	mov    %bl,0x1(%eax,%edi,1)
 c26:	0f b6 5c 39 02       	movzbl 0x2(%ecx,%edi,1),%ebx
 c2b:	88 5c 38 02          	mov    %bl,0x2(%eax,%edi,1)
 c2f:	0f b6 5c 39 03       	movzbl 0x3(%ecx,%edi,1),%ebx
 c34:	88 5c 38 03          	mov    %bl,0x3(%eax,%edi,1)
 c38:	83 c7 04             	add    $0x4,%edi
 c3b:	39 fe                	cmp    %edi,%esi
 c3d:	75 d7                	jne    0xc16
 c3f:	85 d2                	test   %edx,%edx
 c41:	74 1f                	je     0xc62
 c43:	8d 34 38             	lea    (%eax,%edi,1),%esi
 c46:	01 f9                	add    %edi,%ecx
 c48:	31 ff                	xor    %edi,%edi
 c4a:	90                   	nop
 c4b:	90                   	nop
 c4c:	90                   	nop
 c4d:	90                   	nop
 c4e:	90                   	nop
 c4f:	90                   	nop
 c50:	90                   	nop
 c51:	90                   	nop
 c52:	90                   	nop
 c53:	90                   	nop
 c54:	90                   	nop
 c55:	90                   	nop
 c56:	0f b6 1c 39          	movzbl (%ecx,%edi,1),%ebx
 c5a:	88 1c 3e             	mov    %bl,(%esi,%edi,1)
 c5d:	47                   	inc    %edi
 c5e:	39 fa                	cmp    %edi,%edx
 c60:	75 f4                	jne    0xc56
 c62:	5e                   	pop    %esi
 c63:	5f                   	pop    %edi
 c64:	5b                   	pop    %ebx
 c65:	c3                   	ret    
 c66:	57                   	push   %edi
 c67:	56                   	push   %esi
 c68:	8b 7c 24 14          	mov    0x14(%esp),%edi
 c6c:	8b 44 24 0c          	mov    0xc(%esp),%eax
 c70:	85 ff                	test   %edi,%edi
 c72:	7e 58                	jle    0xccc
 c74:	8b 4c 24 10          	mov    0x10(%esp),%ecx
 c78:	89 fa                	mov    %edi,%edx
 c7a:	83 e2 07             	and    $0x7,%edx
 c7d:	31 f6                	xor    %esi,%esi
 c7f:	83 ff 08             	cmp    $0x8,%edi
 c82:	72 38                	jb     0xcbc
 c84:	83 e7 f8             	and    $0xfffffff8,%edi
 c87:	31 f6                	xor    %esi,%esi
 c89:	90                   	nop
 c8a:	90                   	nop
 c8b:	90                   	nop
 c8c:	90                   	nop
 c8d:	90                   	nop
 c8e:	90                   	nop
 c8f:	90                   	nop
 c90:	90                   	nop
 c91:	90                   	nop
 c92:	90                   	nop
 c93:	90                   	nop
 c94:	90                   	nop
 c95:	90                   	nop
 c96:	88 0c 30             	mov    %cl,(%eax,%esi,1)
 c99:	88 4c 30 01          	mov    %cl,0x1(%eax,%esi,1)
 c9d:	88 4c 30 02          	mov    %cl,0x2(%eax,%esi,1)
 ca1:	88 4c 30 03          	mov    %cl,0x3(%eax,%esi,1)
 ca5:	88 4c 30 04          	mov    %cl,0x4(%eax,%esi,1)
 ca9:	88 4c 30 05          	mov    %cl,0x5(%eax,%esi,1)
 cad:	88 4c 30 06          	mov    %cl,0x6(%eax,%esi,1)
 cb1:	88 4c 30 07          	mov    %cl,0x7(%eax,%esi,1)
 cb5:	83 c6 08             	add    $0x8,%esi
 cb8:	39 f7                	cmp    %esi,%edi
 cba:	75 da                	jne    0xc96
 cbc:	85 d2                	test   %edx,%edx
 cbe:	74 0c                	je     0xccc
 cc0:	01 c6                	add    %eax,%esi
 cc2:	90                   	nop
 cc3:	90                   	nop
 cc4:	90                   	nop
 cc5:	90                   	nop
 cc6:	88 0e                	mov    %cl,(%esi)
 cc8:	46                   	inc    %esi
 cc9:	4a                   	dec    %edx
 cca:	75 fa                	jne    0xcc6
 ccc:	5e                   	pop    %esi
 ccd:	5f                   	pop    %edi
 cce:	c3                   	ret    
 ccf:	90                   	nop
 cd0:	90                   	nop
 cd1:	90                   	nop
 cd2:	90                   	nop
 cd3:	90                   	nop
 cd4:	90                   	nop
 cd5:	90                   	nop
 cd6:	55                   	push   %ebp
 cd7:	53                   	push   %ebx
 cd8:	57                   	push   %edi
 cd9:	56                   	push   %esi
 cda:	83 ec 0c             	sub    $0xc,%esp
 cdd:	31 d2                	xor    %edx,%edx
 cdf:	8b 44 24 20          	mov    0x20(%esp),%eax
 ce3:	90                   	nop
 ce4:	90                   	nop
 ce5:	90                   	nop
 ce6:	80 3c 10 00          	cmpb   $0x0,(%eax,%edx,1)
 cea:	8d 52 01             	lea    0x1(%edx),%edx
 ced:	75 f7                	jne    0xce6
 cef:	8d 7a ff             	lea    -0x1(%edx),%edi
 cf2:	80 3d b0 0c 16 00 00 	cmpb   $0x0,0x160cb0
 cf9:	75 1b                	jne    0xd16
 cfb:	c7 05 c0 0c 16 00 f8 	movl   $0xfff8,0x160cc0
 d02:	ff 00 00 
 d05:	c7 05 c4 0c 16 00 00 	movl   $0x0,0x160cc4
 d0c:	00 00 00 
 d0f:	c6 05 b0 0c 16 00 01 	movb   $0x1,0x160cb0
 d16:	89 fe                	mov    %edi,%esi
 d18:	81 e6 f8 ff ff 7f    	and    $0x7ffffff8,%esi
 d1e:	8d ae d0 0c 16 00    	lea    0x160cd0(%esi),%ebp
 d24:	31 c0                	xor    %eax,%eax
 d26:	81 fd c0 0c 17 00    	cmp    $0x170cc0,%ebp
 d2c:	0f 87 ef 00 00 00    	ja     0xe21
 d32:	8d 5e 08             	lea    0x8(%esi),%ebx
 d35:	83 3d c4 0c 16 00 00 	cmpl   $0x0,0x160cc4
 d3c:	8b 0d c0 0c 16 00    	mov    0x160cc0,%ecx
 d42:	89 1c 24             	mov    %ebx,(%esp)
 d45:	89 74 24 04          	mov    %esi,0x4(%esp)
 d49:	75 10                	jne    0xd5b
 d4b:	39 d9                	cmp    %ebx,%ecx
 d4d:	72 0c                	jb     0xd5b
 d4f:	bb c0 0c 16 00       	mov    $0x160cc0,%ebx
 d54:	b8 c8 0c 16 00       	mov    $0x160cc8,%eax
 d59:	eb 41                	jmp    0xd9c
 d5b:	89 7c 24 08          	mov    %edi,0x8(%esp)
 d5f:	bb c0 0c 16 00       	mov    $0x160cc0,%ebx
 d64:	90                   	nop
 d65:	90                   	nop
 d66:	89 df                	mov    %ebx,%edi
 d68:	01 cb                	add    %ecx,%ebx
 d6a:	8b 2c 24             	mov    (%esp),%ebp
 d6d:	8d 6c 1d 10          	lea    0x10(%ebp,%ebx,1),%ebp
 d71:	81 fd c0 0c 17 00    	cmp    $0x170cc0,%ebp
 d77:	0f 87 a4 00 00 00    	ja     0xe21
 d7d:	89 ce                	mov    %ecx,%esi
 d7f:	8d 5c 39 08          	lea    0x8(%ecx,%edi,1),%ebx
 d83:	83 7b 04 00          	cmpl   $0x0,0x4(%ebx)
 d87:	8b 0b                	mov    (%ebx),%ecx
 d89:	75 db                	jne    0xd66
 d8b:	3b 0c 24             	cmp    (%esp),%ecx
 d8e:	72 d6                	jb     0xd66
 d90:	8d 44 3e 10          	lea    0x10(%esi,%edi,1),%eax
 d94:	8b 7c 24 08          	mov    0x8(%esp),%edi
 d98:	8b 74 24 04          	mov    0x4(%esp),%esi
 d9c:	83 c6 18             	add    $0x18,%esi
 d9f:	39 f1                	cmp    %esi,%ecx
 da1:	72 16                	jb     0xdb9
 da3:	2b 4c 24 04          	sub    0x4(%esp),%ecx
 da7:	83 c1 f0             	add    $0xfffffff0,%ecx
 daa:	89 4d 00             	mov    %ecx,0x0(%ebp)
 dad:	c7 45 04 00 00 00 00 	movl   $0x0,0x4(%ebp)
 db4:	8b 34 24             	mov    (%esp),%esi
 db7:	89 33                	mov    %esi,(%ebx)
 db9:	c7 43 04 01 00 00 00 	movl   $0x1,0x4(%ebx)
 dc0:	31 f6                	xor    %esi,%esi
 dc2:	83 ff 03             	cmp    $0x3,%edi
 dc5:	8b 4c 24 20          	mov    0x20(%esp),%ecx
 dc9:	72 36                	jb     0xe01
 dcb:	89 d6                	mov    %edx,%esi
 dcd:	83 e6 fc             	and    $0xfffffffc,%esi
 dd0:	89 f7                	mov    %esi,%edi
 dd2:	31 f6                	xor    %esi,%esi
 dd4:	90                   	nop
 dd5:	90                   	nop
 dd6:	0f b6 1c 31          	movzbl (%ecx,%esi,1),%ebx
 dda:	88 1c 30             	mov    %bl,(%eax,%esi,1)
 ddd:	0f b6 5c 31 01       	movzbl 0x1(%ecx,%esi,1),%ebx
 de2:	88 5c 30 01          	mov    %bl,0x1(%eax,%esi,1)
 de6:	0f b6 5c 31 02       	movzbl 0x2(%ecx,%esi,1),%ebx
 deb:	88 5c 30 02          	mov    %bl,0x2(%eax,%esi,1)
 def:	0f b6 5c 31 03       	movzbl 0x3(%ecx,%esi,1),%ebx
 df4:	88 5c 30 03          	mov    %bl,0x3(%eax,%esi,1)
 df8:	83 c6 04             	add    $0x4,%esi
 dfb:	89 fb                	mov    %edi,%ebx
 dfd:	39 f7                	cmp    %esi,%edi
 dff:	75 d5                	jne    0xdd6
 e01:	f6 c2 03             	test   $0x3,%dl
 e04:	74 1b                	je     0xe21
 e06:	83 e2 03             	and    $0x3,%edx
 e09:	90                   	nop
 e0a:	90                   	nop
 e0b:	90                   	nop
 e0c:	90                   	nop
 e0d:	90                   	nop
 e0e:	90                   	nop
 e0f:	90                   	nop
 e10:	90                   	nop
 e11:	90                   	nop
 e12:	90                   	nop
 e13:	90                   	nop
 e14:	90                   	nop
 e15:	90                   	nop
 e16:	0f b6 1c 31          	movzbl (%ecx,%esi,1),%ebx
 e1a:	88 1c 30             	mov    %bl,(%eax,%esi,1)
 e1d:	46                   	inc    %esi
 e1e:	4a                   	dec    %edx
 e1f:	75 f5                	jne    0xe16
 e21:	83 c4 0c             	add    $0xc,%esp
 e24:	5e                   	pop    %esi
 e25:	5f                   	pop    %edi
 e26:	5b                   	pop    %ebx
 e27:	5d                   	pop    %ebp
 e28:	c3                   	ret    
 e29:	90                   	nop
 e2a:	90                   	nop
 e2b:	90                   	nop
 e2c:	90                   	nop
 e2d:	90                   	nop
 e2e:	90                   	nop
 e2f:	90                   	nop
 e30:	90                   	nop
 e31:	90                   	nop
 e32:	90                   	nop
 e33:	90                   	nop
 e34:	90                   	nop
 e35:	90                   	nop
 e36:	8b 44 24 04          	mov    0x4(%esp),%eax
 e3a:	0f be 4c 24 08       	movsbl 0x8(%esp),%ecx
 e3f:	0f be 10             	movsbl (%eax),%edx
 e42:	39 d1                	cmp    %edx,%ecx
 e44:	74 0d                	je     0xe53
 e46:	84 d2                	test   %dl,%dl
 e48:	74 0a                	je     0xe54
 e4a:	0f be 50 01          	movsbl 0x1(%eax),%edx
 e4e:	40                   	inc    %eax
 e4f:	39 d1                	cmp    %edx,%ecx
 e51:	75 f3                	jne    0xe46
 e53:	c3                   	ret    
 e54:	31 c0                	xor    %eax,%eax
 e56:	c3                   	ret    
 e57:	90                   	nop
 e58:	90                   	nop
 e59:	90                   	nop
 e5a:	90                   	nop
 e5b:	90                   	nop
 e5c:	90                   	nop
 e5d:	90                   	nop
 e5e:	90                   	nop
 e5f:	90                   	nop
 e60:	90                   	nop
 e61:	90                   	nop
 e62:	90                   	nop
 e63:	90                   	nop
 e64:	90                   	nop
 e65:	90                   	nop
 e66:	53                   	push   %ebx
 e67:	56                   	push   %esi
 e68:	ba ff ff ff ff       	mov    $0xffffffff,%edx
 e6d:	8b 4c 24 10          	mov    0x10(%esp),%ecx
 e71:	8b 44 24 0c          	mov    0xc(%esp),%eax
 e75:	90                   	nop
 e76:	80 7c 11 01 00       	cmpb   $0x0,0x1(%ecx,%edx,1)
 e7b:	8d 52 01             	lea    0x1(%edx),%edx
 e7e:	75 f6                	jne    0xe76
 e80:	85 d2                	test   %edx,%edx
 e82:	74 3d                	je     0xec1
 e84:	80 38 00             	cmpb   $0x0,(%eax)
 e87:	74 36                	je     0xebf
 e89:	be 01 00 00 00       	mov    $0x1,%esi
 e8e:	90                   	nop
 e8f:	90                   	nop
 e90:	90                   	nop
 e91:	90                   	nop
 e92:	90                   	nop
 e93:	90                   	nop
 e94:	90                   	nop
 e95:	90                   	nop
 e96:	0f b6 5c 30 ff       	movzbl -0x1(%eax,%esi,1),%ebx
 e9b:	3a 5c 31 ff          	cmp    -0x1(%ecx,%esi,1),%bl
 e9f:	75 15                	jne    0xeb6
 ea1:	84 db                	test   %bl,%bl
 ea3:	74 1c                	je     0xec1
 ea5:	39 f2                	cmp    %esi,%edx
 ea7:	8d 76 01             	lea    0x1(%esi),%esi
 eaa:	75 ea                	jne    0xe96
 eac:	eb 13                	jmp    0xec1
 eae:	90                   	nop
 eaf:	90                   	nop
 eb0:	90                   	nop
 eb1:	90                   	nop
 eb2:	90                   	nop
 eb3:	90                   	nop
 eb4:	90                   	nop
 eb5:	90                   	nop
 eb6:	80 78 01 00          	cmpb   $0x0,0x1(%eax)
 eba:	8d 40 01             	lea    0x1(%eax),%eax
 ebd:	75 ca                	jne    0xe89
 ebf:	31 c0                	xor    %eax,%eax
 ec1:	5e                   	pop    %esi
 ec2:	5b                   	pop    %ebx
 ec3:	c3                   	ret    
 ec4:	00 00                	add    %al,(%eax)
 ec6:	0c 03                	or     $0x3,%al
 ec8:	16                   	push   %ss
 ec9:	00 b0 03 16 00 7f    	add    %dh,0x7f001603(%eax)
 ecf:	03 16                	add    (%esi),%edx
 ed1:	00 7f 03             	add    %bh,0x3(%edi)
 ed4:	16                   	push   %ss
 ed5:	00 7f 03             	add    %bh,0x3(%edi)
 ed8:	16                   	push   %ss
 ed9:	00 7f 03             	add    %bh,0x3(%edi)
 edc:	16                   	push   %ss
 edd:	00 7f 03             	add    %bh,0x3(%edi)
 ee0:	16                   	push   %ss
 ee1:	00 7f 03             	add    %bh,0x3(%edi)
 ee4:	16                   	push   %ss
 ee5:	00 7f 03             	add    %bh,0x3(%edi)
 ee8:	16                   	push   %ss
 ee9:	00 7f 03             	add    %bh,0x3(%edi)
 eec:	16                   	push   %ss
 eed:	00 7f 03             	add    %bh,0x3(%edi)
 ef0:	16                   	push   %ss
 ef1:	00 7f 03             	add    %bh,0x3(%edi)
 ef4:	16                   	push   %ss
 ef5:	00 7f 03             	add    %bh,0x3(%edi)
 ef8:	16                   	push   %ss
 ef9:	00 7f 03             	add    %bh,0x3(%edi)
 efc:	16                   	push   %ss
 efd:	00 7f 03             	add    %bh,0x3(%edi)
 f00:	16                   	push   %ss
 f01:	00 7f 03             	add    %bh,0x3(%edi)
 f04:	16                   	push   %ss
 f05:	00 f5                	add    %dh,%ch
 f07:	03 16                	add    (%esi),%edx
 f09:	00 7f 03             	add    %bh,0x3(%edi)
 f0c:	16                   	push   %ss
 f0d:	00 4c 04 16          	add    %cl,0x16(%esp,%eax,1)
 f11:	00 7f 03             	add    %bh,0x3(%edi)
 f14:	16                   	push   %ss
 f15:	00 7f 03             	add    %bh,0x3(%edi)
 f18:	16                   	push   %ss
 f19:	00 95 04 16 00 28    	add    %dl,0x28001604(%ebp)
 f1f:	6e                   	outsb  %ds:(%esi),(%dx)
 f20:	75 6c                	jne    0xf8e
 f22:	6c                   	insb   (%dx),%es:(%edi)
 f23:	29 00                	sub    %eax,(%eax)
