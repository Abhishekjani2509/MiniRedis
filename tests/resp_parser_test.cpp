#include "miniredis/resp_parser.hpp"
#include "miniredis/resp_encoder.hpp"
#include <gtest/gtest.h>
#include <random>
using namespace miniredis;
TEST(Resp, EveryPrefixAndBinaryPayload) {
    RespParser parser;
    std::string frame = "*3\r\n$3\r\nSET\r\n$0\r\n\r\n$5\r\n";
    frame.append("a\0\r\nb", 5); frame += "\r\n";
    for (std::size_t n=0; n<frame.size(); ++n)
        EXPECT_TRUE(std::holds_alternative<NeedMoreData>(parser.parse(std::string_view(frame).substr(0,n)))) << n;
    auto result = parser.parse(frame+frame);
    ASSERT_TRUE(std::holds_alternative<Complete>(result));
    const auto& c = std::get<Complete>(result);
    EXPECT_EQ(c.bytes_consumed, frame.size());
    ASSERT_EQ(c.args.size(), 3); EXPECT_EQ(c.args[1], ""); EXPECT_EQ(c.args[2], std::string("a\0\r\nb",5));
}
TEST(Resp, RejectsMalformedAndOversizedInput) {
    RespParser p(64);
    for (const auto& s : {"*0\r\n", "*-1\r\n", "*4097\r\n", "*1\r\n$-1\r\n", "*1\r\n$64\r\n", "*1\r\n$1\r\naXX", "*1\r\n*1\r\n", "*999999999999999999999999999"})
        EXPECT_TRUE(std::holds_alternative<ProtocolError>(p.parse(s))) << s;
}
TEST(Resp, ExactReplyBytesAndOutputLimit) {
    EXPECT_EQ(encodeResp2(Reply::simple("PONG")), "+PONG\r\n");
    EXPECT_EQ(encodeResp2(Reply::bulk("")), "$0\r\n\r\n");
    EXPECT_EQ(encodeResp2(Reply::error("ERR bad")), "-ERR bad\r\n");
    EXPECT_EQ(encodeResp2(Reply::array({Reply::bulk("a"),Reply::null(),Reply::number(-2)})), "*3\r\n$1\r\na\r\n$-1\r\n:-2\r\n");
    EXPECT_FALSE(encodeResp2(Reply::bulk("large"), 3));
    EXPECT_FALSE(encodeResp2(Reply::error("ERR\r\ninject")));
}
TEST(Resp, DeterministicMalformedCorpus) {
    std::mt19937 rng(2026); RespParser p(256);
    for (int i=0;i<2000;++i) {
        std::string data(rng()%300, '\0'); for (auto& b:data) b=static_cast<char>(rng()%256);
        auto result=p.parse(data);
        if(auto* c=std::get_if<Complete>(&result)) { EXPECT_LE(c->bytes_consumed,data.size()); }
    }
}

TEST(Resp, RejectsNoncanonicalLengthFields) {
    RespParser parser;
    for (const std::string frame : {"*01\r\n$4\r\nPING\r\n", "*1\r\n$04\r\nPING\r\n",
                                   "*+1\r\n$4\r\nPING\r\n", "*1\r\n$-0\r\n\r\n",
                                   "*1\r\n$00\r\n\r\n", "*1\r\n$+4\r\nPING\r\n"}) {
        EXPECT_TRUE(std::holds_alternative<ProtocolError>(parser.parse(frame))) << frame;
    }
    EXPECT_TRUE(std::holds_alternative<Complete>(parser.parse("*1\r\n$0\r\n\r\n")));
}

TEST(Resp, FragmentedMultiBulkOwnsResultsAndPreservesPipelineBoundary) {
    std::vector<std::string> expected{"MSET","binary",std::string("a\0b\r\n",5),"large",std::string(4096,'x')};
    std::string frame="*"+std::to_string(expected.size())+"\r\n";
    for (const auto& arg:expected) frame+="$"+std::to_string(arg.size())+"\r\n"+arg+"\r\n";
    RespParser parser(frame.size());
    for (std::size_t size=0;size<frame.size();size+=17)
        ASSERT_TRUE(std::holds_alternative<NeedMoreData>(parser.parse(std::string_view(frame).substr(0,size)))) << size;
    for (std::size_t size=frame.size()-3;size<frame.size();++size)
        ASSERT_TRUE(std::holds_alternative<NeedMoreData>(parser.parse(std::string_view(frame).substr(0,size))));
    const auto size=frame.size();
    auto result=parser.parse(frame+"*1\r\n$4\r\nPING\r\n");
    ASSERT_TRUE(std::holds_alternative<Complete>(result));
    frame.assign(size,'z'); // Returned strings must not alias the input.
    EXPECT_EQ(std::get<Complete>(result).args,expected);
    EXPECT_EQ(std::get<Complete>(result).bytes_consumed,size);
    RespParser too_small(size-1);
    std::string original="*5\r\n$4\r\nMSET\r\n$6\r\nbinary\r\n$5\r\n";
    original.append("a\0b\r\n",5); original+="\r\n$5\r\nlarge\r\n$4096\r\n"+std::string(4096,'x')+"\r\n";
    EXPECT_TRUE(std::holds_alternative<ProtocolError>(too_small.parse(original)));
}
