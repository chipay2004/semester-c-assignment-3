package bgu.spl.net.impl.stomp;

import bgu.spl.net.api.StompMessagingProtocolImpl;
import bgu.spl.net.impl.data.Database;
import bgu.spl.net.impl.echo.LineMessageEncoderDecoder;
import bgu.spl.net.srv.Server;

public class StompServer 
{

    public static void main(String[] args) 
    {
        
        if(args[1].equals("reactor"))
        {
            Server.reactor(Runtime.getRuntime().availableProcessors(),
            Integer.valueOf(args[0]), 
            () -> new StompMessagingProtocolImpl(),
            LineMessageEncoderDecoder::new).serve();
        }
        else if(args[1].equals("tpc"))
        {
            Server.threadPerClient(Integer.valueOf(args[0]), 
            () -> new StompMessagingProtocolImpl(),
            LineMessageEncoderDecoder::new).serve();
        }
        else throw new IllegalArgumentException("check args");

        Database.getInstance().printReport();
        

    }
}
