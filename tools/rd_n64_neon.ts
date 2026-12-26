// N64 Original repurposes ten tree resources as masked neon billboards.
// Pins exclude every other course using these ordinary tree names.
const sourceHashes=new Set([
 'bc9384851104112b845bcf00b325c228d62e99406ef75aa61adaaad9735ee20f', // DKtreeA64
 '5218f57287dcff767d10ef4d2a91d33fce1063a65cb5c3af4e26f4240a73359f', // DKtreeB64
 '654c8fac4d8822b87a5e94ee2c2b4459dca20cd5c99e8953be84eed238450488', // TownTreeDS
 '922e0afed043db1061177a7989fc289d31f08506fa24c3b7c280964ce6bb8540', // castletree1
 'cc5a0150a09d71f5ae30a86fefe6174e7a180e4876bf90d5b01fbf157acc470d', // castletree2
 '422a8d77c31da0424f1de73727c6e263872c5c6f3b95313109c20ad02aba771c', // donkytree1GC
 'c580cde4b09aa143c51aa374c8595825db901d197bed501d34590f17c03579b3', // donkytree2GC
 '7419193b9cc7d2dd64395904b908515f5d213fd049818a155fff2a0024854020', // gardentreeDS
 '219ad0a5bbc1cfbc6201a02f6348e5c73de4b45df49f78f1b43a010bfbf673dc', // mariotreeGC
 'cb75a180ec28ed8c5c6951c4c3a1dc7ec5365c1167a884871e2bec5257d0591c', // peachtreeGC
]);
export function isN64NeonSource(sha256:string){return sourceHashes.has(sha256);}
