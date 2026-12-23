#pragma once
#include <string_view>
namespace slam {
inline constexpr const char* native_amiga_v3_pirate_image_sha256="bc712f3ec48a540d07374a61e380c330f128cb2cd565991711223583e2870ce2";
inline std::string_view amiga_v3_table_sha256(std::string_view id){
 if(id=="mean")return "16e0ad4d9bbced7150504b602eebfda5ce5a5b3821902ac04206da0a5562eae4";
 if(id=="pirate")return "003ad065dc9780bc82555befe44b7bb85c1fe6051c26c3ab31e0f7cd6f868af3";
 if(id=="space")return "ff3d5adbf7ad3b476cd0badf5d33e4d25c6912413ad299ebddf55d68e221f7b9";
 if(id=="demon")return "65e7392a53ad114bc946868995ea046d3d94df165dfa1f6ea7bb4b1e66326e61";
 return {};
}
}
