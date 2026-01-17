package bgu.spl.net.api;

public class Commands 
{   public class ClientCommands
    {
        public static final String CONNECT = "CONNECT";
        public static final String SEND = "SEND";
        public static final String SUBSCRIBE = "SUBSCRIBE";
        public static final String UNSUBSCRIBE = "UNSUBSCRIBE";
        public static final String DISCONNECT = "DISCONNECT";
    } 

    public class ServerCommands
    {
        public static final String CONNECTED = "CONNECTED";
        public static final String SEND = "SEND";
        public static final String MESSAGE = "MESSAGE";
        public static final String UNSUBSCRIBE = "UNSUBSCRIBE";
        public static final String RECEIPT = "RECEIPT";
        public static final String ERROR = "ERROR";
    }
}
