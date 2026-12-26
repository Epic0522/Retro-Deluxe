// Pinned source/fog gate for the 13 independently sampled shared-UV groups.
// These pins fail closed if the actual course lighting table or BRRES changes.
import {createHash} from 'node:crypto';
const profiles:Record<string,string>={
  'rd_dx_119_0':'4cbcf61a89d5d8f3a0acf8a9d17f5aea2ebbf390a6a38371c5ba8cfb3a8fa36e',
  'rd_dx_135_0':'3591168003793e5f40d219907469c2dd20c2ea059c878f69719bd1d30685f124',
  'rd_dx_135_1':'f2ef12b4b15320fa6e39f46743c1cf5a752ca59a258dd888e265c2ce150fbe57',
  'rd_dx_137_0':'766a3f9fb0db6f3f35eff89f26dc2af65f0a8eb70c1616dddcd056fdfc4d2cdf',
  'rd_dx_140_0':'0d5e232c6d5e35637a36ea32702b5c24aac0b3e3b3c02a34c1b7116f77542a49',
  'rd_dx_49_0':'3c10136c88d4da6c768e8d528b634d6fd9b3840101e7915c9ebd98a524474016',
};
const lighting='0d67d40a0c0da563d821bd5c35446a34b61f98d4c5aa7667b72f3a175b199954';
const accepted:Record<string,string>={
  'rd_dx_135_0/f48ed094bddcb2b5fc6b507cdddeeb80856289273db089f8f40e1ac9ee1a79a1':'strict-within-samples',
  'rd_dx_135_1/f48ed094bddcb2b5fc6b507cdddeeb80856289273db089f8f40e1ac9ee1a79a1':'strict-within-samples',
  'rd_dx_137_0/ea0d83c7c0f6f673238d351ef38e7f3696c52434a19db337b33c62a6bf5c3f21':'quantization-approximation',
  'rd_dx_137_0/ae5666ef8c5fe4cddae28e49eda8bc979cc97ed438bef6f189bf3ba8e0a226ba':'quantization-approximation',
  'rd_dx_137_0/90f636ce3bc0ef3be7ac75ca4eb1cb471126d646876a00c92395a0a86e429b6d':'strict-within-samples',
  'rd_dx_137_0/b04103b877ba72077401d99dee4b956e0f97427ad91a2a536f3a8c33c1cd3862':'strict-within-samples',
  'rd_dx_137_0/fff36916911cf084ce6703c7da8991ce7e5617e3e328a1514a82b198f35d5b2f':'strict-within-samples',
  'rd_dx_137_0/a6492293d5d0503fcc3527e994f4b24017385b0708d082cbcab9bed19f47a063':'strict-within-samples',
  'rd_dx_137_0/238fb5e03d9752b836a1ce8191dc80da8582563c0b6ffd0bfbedb9171d3f272c':'quantization-approximation',
  'rd_dx_140_0/565f8e528f644cf27942b7daedbfa55e9e2dfe12c1064c40bd3c3738553b0f04':'quantization-approximation',
  'rd_dx_49_0/15efc073b072384843cbb151bacf9ef203354f332e97faeb9cab6dc6260714c9':'strict-within-samples',
};
export function sharedThirdUvPolicy(material:any,context?:{course:string,brresSha256:string,lightingSha256:string}){
 if(!context||!context.course||profiles[context.course]!==context.brresSha256||context.lightingSha256!==lighting)return null;
 const materialHash=createHash('sha256').update(JSON.stringify(material)).digest('hex');
 const arithmeticStatus=accepted[context.course+'/'+materialHash];
 return arithmeticStatus?{materialHash,arithmeticStatus,course:context.course,brresSha256:context.brresSha256,lightingSha256:context.lightingSha256,fogPolicy:'pinned-disabled; unexpected active fog uses object-depth approximation'}:null;
}
